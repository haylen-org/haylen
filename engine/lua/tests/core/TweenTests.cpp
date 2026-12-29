#include <gtest/gtest.h>
#include <lua.hpp>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/TweenManager.hpp"
#include "runtime/Owners.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

TEST(TweenTest, TweensEveryKindOfValue) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        m = require('haylen.math')
        box = {x = 0, angle = math.rad(350), score = 0, label = '', offset = m.vec2(0, 0), tint = m.color(1, 0, 0, 1), hue = m.color(1, 0, 0, 1), position = m.vec2(5, 5)}
        original = box.position
        tween.to(box, 1, {x = 100, angle = math.rad(10), score = 1000, label = 'hello', offset = {10, 20}, tint = '#FF0000FF', ['position.x'] = 25}, {angles = {'angle'}, integers = {'score'}})
        tween.to(box, 1, {hue = '#FF0000FF'}, {colorSpace = 'hsv'})
        faded = {alpha = 1}
        tween.from(faded, 1, {alpha = 0})
        moved = {x = 5}
        tween.by(moved, 1, {x = 10})
        both = {x = 0}
        tween.fromTo(both, 1, {x = 100}, {x = 200})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return faded.alpha"), "0.0");
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return box.x .. ' ' .. string.format('%.4f', box.angle) .. ' ' .. box.score .. ' ' .. box.label"), "50.0 " + std::string(fixture.lua("return string.format('%.4f', math.rad(360))")) + " 500.0 hel");
    EXPECT_EQ(fixture.lua("return box.offset.x .. ',' .. box.offset.y .. ' ' .. box.position.x .. ',' .. box.position.y .. ' ' .. original.x"), "5.0,10.0 15.0,5.0 5.0");
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f %.2f | %.2f %.2f %.2f', box.tint.r, box.tint.g, box.tint.b, box.hue.r, box.hue.g, box.hue.b)"), "0.50 0.00 0.50 | 1.00 0.00 1.00");
    EXPECT_EQ(fixture.lua("return faded.alpha .. ' ' .. moved.x .. ' ' .. both.x"), "0.5 10.0 150.0");
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return box.label .. ' ' .. moved.x .. ' ' .. tween.size()"), "hello 15.0 0");
}

// Vectors and rotations of 3D tween in tables through Lua and in a `Transform3D` natively, rotations by slerp, and HDR colors keep their light above 1.
TEST(TweenTest, TweensVectorsRotationsAndHdrColorsOf3D) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        m = require('haylen.math')
        camera = {eye = m.vec3(0, 0, 0), turn = m.quat(), glow = m.color(0, 0, 0, 1), focus = {at = m.vec3(0, 0, 0)}}
        tween.to(camera, 1, {eye = {10, 0, -10}, turn = m.fromAxisAngle(m.up(), math.pi / 2), glow = {8, 4, 2, 1}, ['focus.at.z'] = -6})
        placed = m.transform3d()
        tween.to(placed, 1, {position = {4, 2, 0}, rotation = m.fromAxisAngle(m.up(), math.pi), ['scale.y'] = 3})
        spun = m.transform3d()
        tween.by(spun, 1, {rotation = m.fromAxisAngle(m.right(), math.pi / 2)})
    )");
    // clang-format on
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return tostring(camera.eye) .. ' ' .. string.format('%.4f', camera.turn:angleTo(m.fromAxisAngle(m.up(), math.pi / 4))) .. ' ' .. string.format('%.1f %.1f', camera.glow.r, camera.focus.at.z)"), "Vec3(5.0, 0.0, -5.0) 0.0000 4.0 -3.0");
    EXPECT_EQ(fixture.lua("return tostring(placed.position) .. ' ' .. string.format('%.4f %.1f', placed.rotation:angle(), placed.scale.y)"), "Vec3(2.0, 1.0, 0.0) 1.5708 2.0");
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return string.format('%.4f %.4f', spun.rotation:angle(), camera.turn:angleTo(m.fromAxisAngle(m.up(), math.pi / 2)))"), "1.5708 0.0000");
    EXPECT_NE(fixture.lua("tween.to(camera, 1, {eye = 'far'})").find("Vec3"), std::string::npos);
}

// The ready-made tweens move the whole `position` and `scale` of a target of 3D, whose hops rise toward positive y and whose paths turn its rotation, and a place of three numbers never loses one on a target of 2D.
TEST(TweenTest, ReadyMadeTweensMoveTargetsOf3DInTheirThreeAxes) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        m = require('haylen.math')
        moved, grown, hopping, walking, curved, shaken = m.transform3d(), m.transform3d(), {position = m.vec3(0, 0, 0)}, m.transform3d(), m.transform3d(), m.transform3d()
        tween.move(moved, 1, {2, 4, -8})
        tween.scale(grown, 1, 3)
        tween.jump(hopping, 1, {4, 0, -4})
        tween.path(walking, 1, {{0, 0, 10}, {10, 0, 10}}, {curved = false, orient = true})
        tween.bezier(curved, 1, {{0, 0, 8}, {8, 0, 0}})
        tween.shake(shaken, 1, 0.5, {seed = 3})
    )");
    // clang-format on
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return tostring(moved.position) .. ' ' .. tostring(grown.scale) .. ' ' .. tostring(hopping.position) .. ' ' .. tostring(curved.position)"), "Vec3(1.0, 2.0, -4.0) Vec3(2.0, 2.0, 2.0) Vec3(2.0, 1.0, -2.0) Vec3(2.0, 0.0, 4.0)");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("local ahead = walking.rotation:rotate(m.forward()) return string.format('%.2f %.2f %.2f %.2f', walking.position.x, walking.position.z, ahead.x, ahead.z)"), "5.00 10.00 1.00 0.00");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return string.format('%.3f', shaken.position:length())"), "0.000");
    EXPECT_NE(fixture.lua("tween.move({x = 0, y = 0}, 1, {1, 2, 3})").find("The tween value of \"position\" has three numbers, but the field takes two."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.path({position = m.vec3(0, 0, 0), rotation = 0}, 1, {{0, 0, 1}}, {orient = true})").find("must be a \"Quat\""), std::string::npos);
}

TEST(TweenTest, TweensFieldsAlongPathsOfTablesAndValues) {
    {
        test::LuaFixture fixture;
        // clang-format off
        fixture.runLua(R"(
            tween = require('haylen.tween')
            m = require('haylen.math')
            hero = {stats = {hp = 100}, body = {position = m.vec2(0, 0)}}
            tween.to(hero, 1, {['stats.hp'] = 50, ['body.position.x'] = 40})
        )");
        // clang-format on
        fixture.frames(4, 0.125);
        EXPECT_EQ(fixture.lua("return hero.stats.hp .. ' ' .. hero.body.position.x"), "75.0 20.0");
    }

    // A field whose holder becomes a value without that field while the tween plays stops the app with the reason.
    for (const auto& [holder, message] : std::vector<std::pair<std::string, std::string>>{{"m.vec2(1, 1)", R"(Cannot tween the field "pos.z" because a "Vec2" has only "x" and "y".)"}, {"m.color(1, 1, 1, 1)", R"(Cannot tween the field "pos.z" because a "Color" has only "r", "g", "b" and "a".)"}}) {
        test::LuaFixture failing;
        failing.runLua("m = require('haylen.math') holder = {pos = {z = 0}} require('haylen.tween').to(holder, 1, {['pos.z'] = 5})");
        failing.frames(2, 0.125);
        EXPECT_EQ(failing.lua("return holder.pos.z"), "1.25");
        failing.runLua("holder.pos = " + holder);
        failing.frames(2, 0.125);
        ASSERT_NE(failing.engine().getError(), nullptr) << holder;
        EXPECT_NE(std::string_view(failing.engine().getError()->what()).find(message), std::string_view::npos) << failing.engine().getError()->what();
    }
}

TEST(TweenTest, RunsCallbacksAndControlsHandles) {
    // The frames of this app never fill the fixed steps that they may run, so each one hands on its whole time to the bit.
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Tweens", "identifier": "com.haylen.app.tweens", "maxFixedSteps": 16})"}});
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        box = {x = 0}
        log = {}
        handle = tween.to(box, 1, {x = 100}, {
            delay = 0.25,
            repeatCount = 1,
            loopMode = 'pingPong',
            ease = 'linear',
            onStart = function() log[#log + 1] = 'start' end,
            onUpdate = function(p) log[#log + 1] = string.format('%.2f', p) end,
            onLoop = function(loop) log[#log + 1] = 'loop ' .. loop end,
            onComplete = function() log[#log + 1] = 'done' end,
            onCancel = function() log[#log + 1] = 'cancel' end,
        })
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return handle.duration .. ' ' .. handle.totalDuration .. ' ' .. handle.delay .. ' ' .. tostring(handle.playing)"), "1.0 2.0 0.25 true");
    fixture.frames(6, 0.125);
    EXPECT_EQ(fixture.lua("return box.x .. ' ' .. handle.time .. ' ' .. handle.progress"), "50.0 0.5 0.25");
    fixture.frames(8, 0.125);
    EXPECT_EQ(fixture.lua("return box.x .. ' ' .. table.concat(log, ',')"), "50.0 start,0.00,0.12,0.25,0.38,0.50,0.62,0.75,0.88,loop 1,1.00,0.88,0.75,0.62,0.50");
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return box.x .. ' ' .. log[#log] .. ' ' .. tostring(handle.active) .. ' ' .. tostring(handle.completed)"), "0.0 done false true");

    // clang-format off
    fixture.runLua(R"(
        toggle = tween.to(box, 2, {x = 20}, {autoRemove = false, paused = true})
        results = {}
        require('async').spawn(function() results[#results + 1] = tostring(toggle:waitAsync():await()) end)
    )");
    // clang-format on
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return box.x .. ' ' .. tostring(toggle.paused) .. ' ' .. tostring(toggle.playing)"), "0.0 true false");
    fixture.runLua("toggle:play().timeScale = 2");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return box.x .. ' ' .. toggle.timeScale"), "5.0 2.0");
    fixture.runLua("toggle.progress = 0.75");
    EXPECT_EQ(fixture.lua("return box.x"), "15.0");
    fixture.runLua("toggle.time = 0.5");
    EXPECT_EQ(fixture.lua("return box.x"), "5.0");
    fixture.runLua("toggle:complete()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return box.x .. ' ' .. table.concat(results, ',') .. ' ' .. tostring(toggle.active)"), "20.0 true true");
    fixture.runLua("toggle:reverse()");
    EXPECT_EQ(fixture.lua("return tostring(toggle.reversed)"), "true");
    fixture.frames(8, 0.125);
    EXPECT_EQ(fixture.lua("return box.x .. ' ' .. tostring(toggle.completed)"), "0.0 true");
    fixture.runLua("toggle:restart():pause() toggle:resume() stopped = toggle:waitAsync() toggle:cancel()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(toggle.active) .. ' ' .. tween.size()"), "false 0");
}

TEST(TweenTest, AwaitsCompletionAndCancels) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        async = require('async')
        box = {x = 0}
        spin = tween.to(box, 1, {x = 10}, {repeatCount = -1, loopMode = 'pingPong', ease = 'sineInOut'})
        results = {}
        local function record(waiting)
            local completed, _, failure = waiting:await()
            results[#results + 1] = completed and 'true' or failure.code
        end
        async.spawn(function()
            local moved = tween.to(box, 0.5, {x = 5})
            spin:cancel()
            record(moved:waitAsync())
            local stopped = tween.to(box, 5, {x = 50})
            async.spawn(function() record(stopped:waitAsync()) end)
            stopped:cancel()
            record(stopped:waitAsync())
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #results") == "3"; }));
    EXPECT_EQ(fixture.lua("return table.concat(results, ',')"), "true,cancelled,cancelled");
    fixture.runLua("stopped = nil local all = tween.to(box, 1, {x = 0}) async.spawn(function() local _, message, failure = all:waitAsync():await() stopped = message .. ' ' .. failure.code end) tween.cancelAll()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tween.size() .. ' ' .. stopped"), "0 The tween stopped before it completed. cancelled");

    // A kept tween that already completed waits for its next completion, and a cancel rejects the wait.
    fixture.runLua("kept = tween.to(box, 0.1, {x = 1}, {autoRemove = false})");
    fixture.frames(2, 0.125);
    fixture.runLua("late = nil async.spawn(function() local _, _, failure = kept:waitAsync():await() late = failure.code end) kept:cancel()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(kept.completed) .. ' ' .. tostring(late)"), "true cancelled");

    // A tween that its own `onComplete` cancels still completed for the code that waits on it.
    fixture.runLua("local ending ending = tween.to(box, 0.1, {x = 2}, {onComplete = function() ending:cancel() end}) ended = nil async.spawn(function() ended = ending:waitAsync():await() end)");
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return tostring(ended)"), "true");

    // The wait gives up when its owner or its cancellation ends first, while the tween plays on.
    // clang-format off
    fixture.runLua(R"(
        owner, cancellation, givenUp = {}, require('haylen').newCancellation(), {}
        long = tween.to(box, 5, {x = 9})
        local function giveUp(waiting)
            async.spawn(function()
                local _, message, failure = waiting:await()
                givenUp[#givenUp + 1] = message .. ' ' .. failure.code
            end)
        end
        giveUp(long:waitAsync({owner = owner}))
        giveUp(long:waitAsync({cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #givenUp") == "2"; }));
    EXPECT_EQ(fixture.lua("return givenUp[1] .. ' | ' .. givenUp[2] .. ' | ' .. tostring(long.playing)"), "The call \"tween:waitAsync\" was cancelled. cancelled | The call \"tween:waitAsync\" was cancelled. cancelled | true");
    EXPECT_NE(fixture.lua("return select(2, pcall(long.waitAsync, long, {seconds = 1}))").find("Unknown option \"seconds\"."), std::string::npos);
}

TEST(TweenTest, BuildsTimelinesAndStaggers) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        box = {x = 0, y = 0}
        log = {}
        line = tween.timeline({onStep = function(step) log[#log + 1] = 'step ' .. step end, onComplete = function() log[#log + 1] = 'done' end})
        line:append(tween.to(box, 1, {x = 10}))
            :join(tween.to(box, 0.5, {y = 5}))
            :append(function() log[#log + 1] = 'call ' .. box.x end)
            :addLabel('rest')
            :append(0.5)
            :append(tween.to(box, 1, {x = 0}))
            :insert(0.25, function() log[#log + 1] = 'early' end)
            :insert('rest', tween.to(box, 0.5, {y = 0}))
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return line.duration .. ' ' .. line.size .. ' ' .. tween.size()"), "2.5 7 1");
    fixture.frames(6, 0.125);
    EXPECT_EQ(fixture.lua("return box.x .. ' ' .. box.y"), "7.5 5.0");
    fixture.frames(14, 0.125);
    EXPECT_EQ(fixture.lua("return box.x .. ' ' .. box.y .. ' ' .. table.concat(log, ',')"), "0.0 0.0 early,call 10.0,step 1,step 2,step 3,step 4,done");

    // clang-format off
    fixture.runLua(R"(
        rows = {{v = 0}, {v = 0}, {v = 0}}
        wave = tween.stagger(rows, 0.5, function(row, index) return tween.to(row, 1, {v = index}) end, {origin = 'end', tag = 'wave'})
    )");
    // clang-format on
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return rows[1].v .. ' ' .. rows[2].v .. ' ' .. rows[3].v .. ' ' .. wave.duration .. ' ' .. wave.tag"), "0 0.0 1.5 2.0 wave");
    fixture.runLua("wave:seek(2)");
    EXPECT_EQ(fixture.lua("return rows[1].v .. ' ' .. rows[2].v .. ' ' .. rows[3].v"), "1.0 2.0 3.0");

    fixture.runLua("marked = tween.timeline({autoRemove = false}):append(tween.to(box, 1, {x = 4})):addLabel('half', 0.5)");
    fixture.runLua("marked:seek('half')");
    EXPECT_EQ(fixture.lua("return box.x"), "2.0");

    // A joined function runs at the start of the last step.
    fixture.runLua("joined = false walker = {x = 0} tween.timeline():append(tween.to(walker, 1, {x = 1})):join(function() joined = true end)");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return tostring(joined) .. ' ' .. walker.x"), "true 0.25");

    EXPECT_NE(fixture.lua("tween.timeline():append(tween.to(box, 1, {x = 1}, {speedBased = true}))").find("speed-based"), std::string::npos);
    EXPECT_NE(fixture.lua("marked:insert('missing', function() end)").find("no label named \"missing\""), std::string::npos);
    EXPECT_NE(fixture.lua("tween.stagger({{v = 1}}, 1, function() return 5 end)").find("haylen.Tween expected"), std::string::npos);
}

// A stagger that refuses one of the tweens that `make` returns places none of them, so they keep playing where they were.
TEST(TweenTest, AStaggerThatFailsLeavesItsTweensPlaying) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        box = {x = 0}
        shared = tween.to(box, 1, {x = 10})
        refused, message = pcall(tween.stagger, {{}, {}}, 0.1, function() return shared end)
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(refused) .. ' ' .. message"), "false A stagger cannot hold the same tween twice.");
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return box.x"), "5.0");
    EXPECT_EQ(fixture.lua("shared:cancel() return tostring(shared.active)"), "false");
}

// A function that a timeline calls belongs to the owner of the timeline, so it never keeps the owner alive.
TEST(TweenTest, TimelineFunctionsKeepNoOwnerAlive) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        owners = setmetatable({}, {__mode = 'k'})
        do
            local owner = {calls = 0}
            owners[owner] = true
            looping = tween.timeline({owner = owner, repeatCount = -1})
                :append(0.1)
                :append(function() owner.calls = owner.calls + 1 end)
                :join(function() owner.calls = owner.calls + 1 end)
                :insert(0.05, function() owner.calls = owner.calls + 1 end)
        end
    )");
    // clang-format on
    fixture.frames(4, 0.125);
    fixture.runLua("collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(next(owners)) .. ' ' .. tostring(looping.active)"), "nil false");
}

// An easing whose value is not a finite number stops the app with the reason instead of tweening to nowhere.
TEST(TweenTest, RefusesAnEasingThatIsNotFinite) {
    test::LuaFixture fixture;
    fixture.runLua("label = {s = 'abc'} require('haylen.tween').to(label, 1, {s = 'xyz'}, {ease = function() return 0 / 0 end})");
    fixture.frames(2, 0.125);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("The easing of a tween returned a value that is not a finite number."), std::string::npos);
    EXPECT_EQ(fixture.lua("return label.s"), "abc");
}

TEST(TweenTest, PlaysReadyMadeTweens) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        m = require('haylen.math')
        sprite = {x = 0, y = 0, scaleX = 1, scaleY = 1, rotation = math.rad(350), color = m.color(1, 1, 1, 1)}
        tween.move(sprite, 1, {100, 50})
        tween.scale(sprite, 1, 3)
        tween.rotate(sprite, 1, math.rad(10))
        tween.fade(sprite, 1, 0)
        hopper = {x = 0, y = 0}
        tween.jump(hopper, 1, {100, 0}, {power = 40, jumps = 2})
        walker = {x = 0, y = 0, rotation = 0}
        tween.path(walker, 1, {{10, 0}, {10, 30}}, {curved = false, orient = true})
        curve = {position = m.vec2(0, 0)}
        tween.bezier(curve, 1, {{0, 100}, {100, 0}}, {field = 'position'})
        light = {alpha = 1}
        tween.blink(light, 1, 2, {field = 'alpha'})
        tinted = {color = m.color(1, 1, 1, 1)}
        tween.tint(tinted, 1, '#FF000000')
    )");
    // clang-format on
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return hopper.x .. ',' .. hopper.y .. ' ' .. walker.x .. ',' .. walker.y .. ' ' .. light.alpha"), "25.0,-40.0 10.0,0.0 0.0");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return sprite.x .. ',' .. sprite.y .. ' ' .. sprite.scaleX .. ',' .. sprite.scaleY .. ' ' .. string.format('%.4f', sprite.rotation) .. ' ' .. sprite.color.a .. ' ' .. curve.position.y .. ' ' .. light.alpha"), "50.0,25.0 2.0,2.0 " + fixture.lua("return string.format('%.4f', math.rad(360))") + " 0.5 50.0 1.0");
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return walker.x .. ',' .. walker.y .. ' ' .. string.format('%.3f', walker.rotation) .. ' ' .. light.alpha .. ' ' .. tinted.color.r .. ' ' .. tinted.color.g"), "10.0,30.0 " + fixture.lua("return string.format('%.3f', math.pi / 2)") + " 1.0 0.0 0.0");

    // clang-format off
    fixture.runLua(R"(
        shaken = {x = 10, y = 10}
        tween.shake(shaken, 1, 5, {vibrato = 6, seed = 3})
        punched = {offset = 0}
        tween.punch(punched, 1, 8, {field = 'offset', vibrato = 3})
        samples = {}
        tween.to({}, 1, {}, {onUpdate = function() samples[#samples + 1] = shaken.x ~= 10 or shaken.y ~= 10 end})
    )");
    // clang-format on
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return tostring(samples[1] or samples[2])"), "true");
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return shaken.x .. ',' .. shaken.y .. ' ' .. string.format('%.3f', punched.offset)"), "10.0,10.0 0.000");

    // Ready-made tweens take a pair of number fields, a whole value for a scale, the hidden value of a blink and an overwrite of the tweens before them.
    // clang-format off
    fixture.runLua(R"(
        pair = {px = 0, py = 0}
        tween.move(pair, 1, {10, 20}, {field = {'px', 'py'}})
        sized = {size = m.vec2(1, 1)}
        tween.scale(sized, 1, m.vec2(3, 5), {field = 'size'})
        glow = {alpha = 1}
        tween.blink(glow, 1, 2, {field = 'alpha', hidden = 0.25})
        runner = {x = 0, y = 0}
        older = tween.move(runner, 1, {100, 0})
        newer = tween.move(runner, 1, {0, 100}, {overwrite = true})
    )");
    // clang-format on
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return pair.px .. ',' .. pair.py .. ' ' .. sized.size.x .. ',' .. sized.size.y .. ' ' .. glow.alpha"), "2.5,5.0 1.5,2.0 0.25");
    EXPECT_EQ(fixture.lua("return tostring(older.active) .. ' ' .. runner.x .. ',' .. runner.y"), "false 0.0,25.0");

    EXPECT_NE(fixture.lua("tween.path({v = 1}, 1, {{1, 1}}, {field = 'v'})").find("needs a \"Vec2\" field"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.bezier({x = 0, y = 0}, 1, {{1, 1}})").find("one or two control points"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.move({x = 0, y = 0}, 1, {1, 1}, {field = {'x'}})").find("two number field names"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.blink({p = m.vec2(1, 1)}, 1, 2, {field = 'p'})").find("\"hidden\" option"), std::string::npos);
}

TEST(TweenTest, AnimatesNativePropertiesWithoutLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        m = require('haylen.math')
        camera = require('haylen.graphics2d').newCamera()
        point = m.vec2(0, 0)
        tween.to(camera, 1, {zoom = {3, 5}, ['position.x'] = 40, rotation = 1})
        tween.move(point, 1, {10, 20})
    )");
    // clang-format on
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return camera.zoom.x .. ',' .. camera.zoom.y .. ' ' .. camera.position.x .. ' ' .. camera.rotation .. ' ' .. point.x .. ',' .. point.y"), "2.0,3.0 20.0 0.5 5.0,10.0");

    // A collected target stops its tweens before they write again.
    fixture.runLua("point = nil collectgarbage() collectgarbage()");
    fixture.frames(2, 0.125);
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return tween.size()"), "0");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    // A property of a userdata that has no native form, such as the time scale of a tween, tweens through its Lua accessors.
    fixture.runLua("crawler = {x = 0} slow = tween.to(crawler, 10, {x = 10}) tween.to(slow, 1, {timeScale = 3})");
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return slow.timeScale"), "2.0");
}

TEST(TweenTest, TiesTweensToTargetsOwnersAndTags) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        scene = require('haylen.scene')
        tween.to({x = 0}, 1, {x = 1})
        collectgarbage() collectgarbage()
        level = {}
        box = {x = 0, y = 0}
        owned = tween.to(box, 10, {x = 10}, {owner = level})
        scene.push(level)
    )");
    // clang-format on
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return tween.size() .. ' ' .. tostring(owned.active)"), "1 true");
    fixture.runLua("scene.pop()");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return tostring(owned.active) .. ' ' .. string.format('%.3f', box.x)"), "false 0.375");

    // An owner that is collected ends its tweens at the end of the frame, and the callbacks it held went away with it.
    fixture.runLua("local owner = {} held = tween.to(box, 10, {y = 10}, {owner = owner, onCancel = function() cancelled = true end}) owner = nil collectgarbage() collectgarbage()");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return tostring(cancelled) .. ' ' .. tostring(held.active)"), "nil false");

    // clang-format off
    fixture.runLua(R"(
        first = tween.to(box, 1, {x = 5, y = 5})
        second = tween.to(box, 1, {x = 9}, {overwrite = true})
        other = {v = 0}
        tagged = tween.to(other, 1, {v = 1}, {tag = 'hud'})
        tween.setTagTimeScale('hud', 2)
    )");
    // clang-format on
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return tostring(first.active) .. ' ' .. other.v .. ' ' .. tween.tagTimeScale('hud')"), "true 0.5 2.0");
    fixture.runLua("tween.pauseTag('hud')");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return other.v"), "0.5");
    EXPECT_EQ(fixture.lua("told = false local quiet = tween.to({x = 0}, 1, {x = 1}, {tag = 'quiet', autoRemove = false, onComplete = function() told = true end}) tween.completeTag('quiet', {callbacks = false}) quiet:restart() quiet:complete({callbacks = false}) return tostring(told) .. ' ' .. tostring(quiet.completed)"), "false true");
    EXPECT_NE(fixture.lua("quiet = tween.to({x = 0}, 1, {x = 1}, {tag = 'quiet'}) quiet:complete(false)").find("table expected"), std::string::npos);
    fixture.runLua("tween.cancelTag('quiet') tween.resumeTag('hud') tween.completeTag('hud')");
    EXPECT_EQ(fixture.lua("return other.v .. ' ' .. tostring(tagged.active)"), "1.0 false");
    fixture.runLua("tween.cancelTag('none') tween.cancelTarget(box)");
    EXPECT_EQ(fixture.lua("return tostring(first.active) .. ' ' .. tostring(second.active) .. ' ' .. tween.size()"), "false false 0");
}

TEST(TweenTest, EndedTweensLetGoOfCallbacksThatReferToThem) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        tracker = setmetatable({}, {__mode = 'k'})
        do
            local completed
            completed = tween.to({x = 0}, 0.1, {x = 1}, {onComplete = function() finished = completed.completed end})
            local cancelled
            cancelled = tween.to({x = 0}, 10, {x = 1}, {onUpdate = function() cancelled:cancel() end, onCancel = function() stopped = cancelled.active end})
            tracker[completed] = true
            tracker[cancelled] = true
        end
    )");
    // clang-format on
    fixture.frames(10);
    fixture.runLua("collectgarbage() collectgarbage()");
    EXPECT_EQ(fixture.lua("return tostring(finished) .. ' ' .. tostring(stopped) .. ' ' .. tostring(next(tracker))"), "true false nil");
}

// An easing function holds no tween and no owner alive: an ended tween lets go of it, and a tween with an owner holds it through the owner.
TEST(TweenTest, EasingFunctionsKeepNoTweenAndNoOwnerAlive) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        tweens = setmetatable({}, {__mode = 'k'})
        owners = setmetatable({}, {__mode = 'k'})
        box = {x = 0, y = 0}
        do
            local ended
            ended = tween.to({x = 0}, 0.1, {x = 1}, {ease = function(t) return ended and t or 0 end})
            tweens[ended] = true
            local owner = {}
            owners[owner] = true
            looping = tween.to(box, 1, {y = 1}, {owner = owner, repeatCount = -1, ease = function(t) return owner and t or 0 end})
        end
        local cancelling
        cancelling = tween.to(box, 1, {x = 1}, {ease = function(t) cancelling:cancel() return t end})
    )");
    // clang-format on
    fixture.frames(10);
    fixture.runLua("collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(next(tweens)) .. ' ' .. tostring(next(owners)) .. ' ' .. tostring(looping.active) .. ' ' .. box.x"), "nil nil false 0");
}

TEST(TweenTest, RunsByProcessModeAndTime) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        tween = require('haylen.tween')
        a, b, c, d = {v = 0}, {v = 0}, {v = 0}, {v = 0}
        tween.to(a, 1, {v = 1})
        tween.to(b, 1, {v = 1}, {processMode = 'whenPaused'})
        tween.to(c, 1, {v = 1}, {processMode = 'always', timeSource = 'unscaled'})
        tween.to(d, 1, {v = 1}, {timeSource = 'fixedStep', speedBased = false})
        haylen.setTimeScale(0.5)
        haylen.setPaused(true)
    )");
    // clang-format on
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return a.v .. ' ' .. b.v .. ' ' .. c.v .. ' ' .. d.v"), "0 0.25 0.5 0");
    fixture.runLua("haylen.setPaused(false) haylen.setTimeScale(1)");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return a.v .. ' ' .. b.v .. ' ' .. string.format('%.2f', d.v)"), "0.25 0.25 0.25");
    EXPECT_NE(fixture.lua("tween.to(a, 1, {v = 1}, {processMode = 'sometimes'})").find("sometimes"), std::string::npos);

    fixture.runLua("fast = {v = 0} ship = tween.to(fast, 100, {v = 50}, {speedBased = true})");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return fast.v .. ' ' .. ship.duration"), "25.0 0.5");
}

TEST(TweenTest, EasesWithEveryKindOfCurve) {
    test::LuaFixture fixture;
    fixture.runLua("m = require('haylen.math') tween = require('haylen.tween')");
    EXPECT_EQ(fixture.lua("return string.format('%.3f', m.ease('quadIn', 0.5))"), "0.250");
    EXPECT_EQ(fixture.lua("return m.ease({steps = 4}, 0.3) .. ' ' .. m.ease({steps = 4, position = 'start'}, 0.3)"), "0.25 0.5");
    EXPECT_EQ(fixture.lua("return string.format('%.3f', m.ease({cubicBezier = {0.25, 0.1, 0.25, 1}}, 0.5))"), "0.802");
    EXPECT_EQ(fixture.lua("return m.ease({points = {0, 1, 0}}, 0.25) .. ' ' .. string.format('%.2f', m.ease({points = {{0, 0}, {0.5, 0.2}, {1, 1}}}, 0.75))"), "0.5 0.60");
    EXPECT_EQ(fixture.lua("return m.ease(function(t) return t * t * t end, 0.5)"), "0.125");
    EXPECT_EQ(fixture.lua("return tostring(m.ease({curve = 'backOut', overshoot = 3}, 0.6) > m.ease('backOut', 0.6))"), "true");
    EXPECT_EQ(fixture.lua("return tostring(m.ease({curve = 'elasticOut', amplitude = 2, period = 0.5}, 0.2) ~= m.ease('elasticOut', 0.2))"), "true");
    EXPECT_NE(fixture.lua("m.ease({curve = 'quadIn', overshoot = 2}, 0.5)").find("overshoot only applies"), std::string::npos);
    EXPECT_NE(fixture.lua("m.ease({cubicBezier = {2, 0, 0, 1}}, 0.5)").find("between 0 and 1"), std::string::npos);
    EXPECT_NE(fixture.lua("m.ease({cubicBezier = {0.25, 0.1}}, 0.5)").find("A \"cubicBezier\" curve needs the four numbers \"x1\", \"y1\", \"x2\" and \"y2\"."), std::string::npos);
    EXPECT_NE(fixture.lua("m.ease(5, 0.5)").find("easing curve name, function or table expected, got number"), std::string::npos);
    EXPECT_NE(fixture.lua("m.ease({speed = 1}, 0.5)").find("Unknown option \"speed\""), std::string::npos);
    EXPECT_NE(fixture.lua("m.ease({steps = 4294967297}, 0.5)").find("The option \"steps\""), std::string::npos);
    EXPECT_NE(fixture.lua("m.ease(function() return 'x' end, 0.5)").find("must return a number"), std::string::npos);

    fixture.runLua("box = {x = 0} tween.to(box, 1, {x = 10}, {ease = {steps = 2}})");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return box.x"), "0.0");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return box.x"), "5.0");
}

// A curve that the app adds by name eases tweens and the math of easing like a standard curve, and leaves with its owner or once it is removed.
TEST(TweenTest, EasesWithTheCurvesThatTheAppAdds) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        m = require('haylen.math')
        tween = require('haylen.tween')
        square = tween.addEasing('game.square', function(t) return t * t end)
        owner = {}
        tween.addEasing('game.steps', {steps = 2}, {owner = owner})
        box = {x = 0}
        tween.to(box, 1, {x = 8}, {ease = 'game.square'})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return m.ease('game.square', 0.5) .. ' ' .. m.ease('game.steps', 0.6)"), "0.25 0.5");
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return box.x"), "2.0");

    EXPECT_NE(fixture.lua("tween.addEasing('game.square', function(t) return t end)").find("An easing curve named \"game.square\" was already added."), std::string::npos);
    EXPECT_EQ(fixture.lua("local own = tween.addEasing('quadIn', function(t) return t end) local during = m.ease('quadIn', 0.5) .. ' ' .. m.ease('haylen.quadIn', 0.5) own:disconnect() return during .. ' ' .. m.ease('quadIn', 0.5)"), "0.5 0.25 0.25");
    EXPECT_NE(fixture.lua("tween.addEasing('haylen.soft', function(t) return t end)").find("The name \"haylen.soft\" starts with \"haylen.\", which only the engine gives."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.addEasing('game.other', function(t) return t end, {after = 1})").find("Unknown option \"after\""), std::string::npos);

    fixture.runLua("square:disconnect()");
    lua_State* L = fixture.lua();
    lua_getglobal(L, "owner");
    lua::Owners::release(L, -1);
    lua_pop(L, 1);
    EXPECT_NE(fixture.lua("m.ease('game.square', 0.5)").find("There is no easing curve named \"game.square\"."), std::string::npos);
    EXPECT_NE(fixture.lua("m.ease('game.steps', 0.5)").find("There is no easing curve named \"game.steps\"."), std::string::npos);
    EXPECT_EQ(fixture.lua("return tostring(square.connected)"), "false");
}

// An interpolator that the app adds blends the values of the tweens that name it, and a motion moves them with the parameters of each tween, until their owner ends or they are removed.
TEST(TweenTest, BlendsAndMovesWithTheInterpolatorsAndMotionsThatTheAppAdds) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        step = tween.addInterpolator('game.step', function(from, to, t) return t < 0.5 and from or to end)
        owner = {}
        scaled = tween.addMotion('game.scaled', {
            evaluate = function(from, to, t, factor) return from + (to - from) * t * factor end,
            distance = function(from, to, factor) return (to - from) * factor end,
        }, {owner = owner})
        stepped = {x = 0}
        moved = {x = 0}
        tween.to(stepped, 1, {x = 8}, {interpolator = 'game.step'})
        tween.to(moved, 1, {x = 8}, {motion = 'game.scaled', motionParameters = 0.5})
    )");
    // clang-format on
    fixture.frames(3, 0.125);
    EXPECT_EQ(fixture.lua("return stepped.x .. ' ' .. moved.x"), "0.0 1.5");
    fixture.frames(5, 0.125);
    EXPECT_EQ(fixture.lua("return stepped.x .. ' ' .. moved.x"), "8.0 4.0");

    EXPECT_NE(fixture.lua("tween.addInterpolator('game.step', function() end)").find("An interpolator named \"game.step\" was already added."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.addMotion('game.other', {})").find("The motion \"game.other\" needs the function \"evaluate\"."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.addMotion('game.other', {evaluate = function() end, speed = 1})").find("Unknown option \"speed\""), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to({x = 0}, 1, {x = 1}, {motionParameters = 2})").find("The tween option \"motionParameters\" needs the option \"motion\""), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to({x = 0}, 1, {x = 1}, {interpolator = 'game.missing'})").find("There is no interpolator named \"game.missing\"."), std::string::npos);

    fixture.runLua("step:disconnect()");
    lua_State* L = fixture.lua();
    lua_getglobal(L, "owner");
    lua::Owners::release(L, -1);
    lua_pop(L, 1);
    EXPECT_NE(fixture.lua("tween.to({x = 0}, 1, {x = 1}, {interpolator = 'game.step'})").find("There is no interpolator named \"game.step\"."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to({x = 0}, 1, {x = 1}, {motion = 'game.scaled'})").find("There is no motion named \"game.scaled\"."), std::string::npos);
    EXPECT_EQ(fixture.lua("return tostring(scaled.connected)"), "false");
}

TEST(TweenTest, ReportsMistakes) {
    test::LuaFixture fixture;
    fixture.runLua("tween = require('haylen.tween') box = {x = 0, name = {}}");
    EXPECT_NE(fixture.lua("tween.to(box, 1, {x = 1}, {speed = 2})").find("Unknown option \"speed\""), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(box, 1, {name = 'x'})").find("not a number, a \"Vec2\", a \"Vec3\", a \"Quat\", a \"Color\" or a text"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(box, 1, {x = 'far'})").find("must be a number"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(box, 1, {[1] = 2})").find("tween fields are named by strings"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(box, 0, {x = 1})").find("positive duration"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(box, 1, {x = 1}, {onUpdate = 3})").find("must be a function"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(box, 1, {['a..b'] = 1})").find("empty part"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(box, 1, {['x.y'] = 1})").find("part of its path is number"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.fromTo(box, 1, {x = 1}, {})").find("needs an end value for the field \"x\""), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(5, 1, {})").find("must be a table or a userdata"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to({label = 'a'}, 1, {label = 5})").find("The tween value of \"label\" must be a text."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(box, 1, {x = 1}, {angles = 'x'})").find("The tween option \"angles\" must be a list of field names."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to({tint = require('haylen.math').color(1, 1, 1, 1)}, 1, {tint = '#000000FF'}, {colorSpace = 'lab'})").find("The option \"colorSpace\" of \"to\" is invalid: unknown value 'lab'."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(box, 1, {x = 1}, {loopMode = 'bounce'})").find("unknown value 'bounce'"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.stagger({{v = 0}}, 1, function(row) return tween.to(row, 1, {v = 1}) end, {origin = 'middle'})").find("unknown value 'middle'"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.stagger({{v = 0}}, 0 / 0, function(row) return tween.to(row, 1, {v = 1}) end)").find("A stagger needs a finite number of seconds between its tweens."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.timeline():insert(0 / 0, function() end)").find("A timeline cannot place anything at a time that is not a number."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.timeline():addLabel('lost', 0 / 0)").find("A timeline cannot place anything at a time that is not a number."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.blink(box, 1, 4294967297, {field = 'x'})").find("bad argument #3 to 'blink' (integer out of range)"), std::string::npos);
    EXPECT_NE(fixture.lua("tween.shake({label = 'a'}, 1, 'b', {field = 'label'})").find("A shake tween needs a number field, a \"Vec2\" field, a \"Vec3\" field or a pair of number fields."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.punch({tint = require('haylen.math').color(1, 1, 1, 1)}, 1, '#000000FF', {field = 'tint'})").find("A punch tween needs a number field, a \"Vec2\" field, a \"Vec3\" field or a pair of number fields."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.path({x = 0, y = 0, heading = 'north'}, 1, {{1, 1}}, {orient = true, orientField = 'heading'})").find("The field \"heading\" that \"orient\" turns must be a number."), std::string::npos);

    // Fields that are no native property of a userdata go through Lua, which reaches only what the object has.
    fixture.runLua("camera = require('haylen.graphics2d').newCamera()");
    EXPECT_NE(fixture.lua("tween.move(camera, 1, {1, 1}, {field = {'position', 'zoom'}})").find("Cannot tween the field \"position\" as part of a \"Vec2\" because it is not a number."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(camera, 1, {['zoom.z'] = 2})").find("has no member \"z\""), std::string::npos);

    // A list counts the elements it holds, whatever its `__len` claims.
    EXPECT_NE(fixture.lua("tween.path({x = 0, y = 0}, 1, setmetatable({}, {__len = function() return -1 end}))").find("A path needs at least one point."), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        target = setmetatable({}, {__index = function() return 0 end, __newindex = function() error('setter refused') end})
        tween.to(target, 1, {x = 5})
    )");
    // clang-format on
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("setter refused"), std::string::npos);
}

TEST(CoroutineCallbacksTest, CallbacksRegisteredInCoroutinesRunAfterTheCoroutineEnds) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        async = require('async')
        timer = require('haylen.timer')
        tween = require('haylen.tween')
        fired = {}
        box = {x = 0}
        async.spawn(function()
            timer.after(0.1, function() fired[#fired + 1] = 'timer' end)
            tween.to(box, 0.1, {x = 1}, {onComplete = function() fired[#fired + 1] = 'tween' end})
        end)
    )");
    // clang-format on
    fixture.runLua("collectgarbage()");
    fixture.frames(4, 0.1);
    EXPECT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("collectgarbage() return table.concat(fired, ',')"), "timer,tween");
}

// A target that its owner releases, as a scene table that unloads, stops the tweens of that target, and the tweens it takes after the release are its tweens again for `cancelTarget`.
TEST(TweenTest, AReleasedTargetStopsItsTweensAndTakesNewOnes) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        box = {x = 0}
        before = tween.to(box, 1, {x = 100})
    )");
    // clang-format on
    fixture.frames(2, 0.125);

    lua_State* L = fixture.lua();
    lua_getglobal(L, "box");
    lua::Owners::release(L, -1);
    lua_pop(L, 1);
    fixture.runLua("held = box.x");
    fixture.frames(2, 0.125);
    EXPECT_EQ(fixture.lua("return tostring(before.active) .. ' ' .. tostring(box.x == held and held > 0)"), "false true");

    fixture.runLua("after = tween.to(box, 1, {x = 0}) tween.cancelTarget(box) tween.cancelTarget(5)");
    EXPECT_EQ(fixture.lua("return tostring(after.active) .. ' ' .. tween.size()"), "false 0");
}

} // namespace haylen::lua::core
