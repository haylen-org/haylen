#include <gtest/gtest.h>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/animation/BlendNodeProvider.hpp"
#include "haylen/animation/BlendNodesClient.hpp"
#include "haylen/animation/TrackProvider.hpp"
#include "haylen/animation/TracksClient.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/Vec4.hpp"

#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::lua::animation3d {

// Runs the `animator3d` component of 3D nodes and its `Animator3D` handle from Lua on the headless engine.
class Animator3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            animation3d = require('haylen.animation3d')
            nodes3d = require('haylen.nodes3d')
            walk = animation3d.newClip({
                name = 'walk',
                tracks = {
                    animation3d.newTrack({target = 'Hips', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 0, 1, 0}}),
                    animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {1, 0, 0, 2, 0, 0}}),
                    animation3d.newTrack({target = 'Hips', property = 'mood', type = 'string', interpolation = 'step', times = {0, 0.5}, strings = {'calm', 'happy'}}),
                },
                events = {{time = 0.25, name = 'step'}},
            })
            arm = animation3d.newSkeleton({{name = 'Root'}, {name = 'Hand', parent = 1}})
            nodesWorld = require('haylen.nodes').newWorld()
            tree = nodes3d.tree(nodesWorld)
            character = tree:add({name = 'Character', children = {{name = 'Hips'}}})
            component = character:addComponent('animator3d', {clip = 'walk', loop = 'once'})
            animator = animation3d.animator(component)
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// An animator waits for the clip it names, plays it on the nodes of its subtree and on the bones of its skeleton, and reads the values of its other tracks.
TEST_F(Animator3DTest, PlaysItsClipOnNodesAndBones) {
    EXPECT_EQ(lua("return tostring(animator.playing) .. ' ' .. animator.clip .. ' ' .. tostring(animator:value('Hips', 'mood'))"), "false walk nil");
    fixture.runLua("animator.skeleton = arm animator:addClip(walk)");
    fixture.frames(30);
    EXPECT_EQ(lua("return string.format('%.2f %.2f %s %s %d', character:find('Hips').y, animator:modelMatrix('Hand'):translation().x, animator:value('Hips', 'mood'), animator.loop, #animator.clips)"), "0.50 1.50 happy once 1");
    EXPECT_EQ(lua("return component:get('clip') .. ' ' .. string.format('%.2f', component:get('time')) .. ' ' .. tostring(animator.skeleton == arm)"), "walk 0.50 true");

    fixture.runLua("animator.paused = true component:set('speed', 2)");
    fixture.frames(5);
    EXPECT_EQ(lua("return string.format('%.2f %.1f', animator.time, animator.speed)"), "0.50 2.0");
    EXPECT_EQ(lua("animator:removeClip('walk') return tostring(animator.playing) .. ' ' .. animator.clip"), "false walk");
    EXPECT_EQ(lua("animator.clip = nil return tostring(animator.clip)"), "nil");
}

// An animator mixes the weights of the morph targets that its clip keys on a node of its subtree, which a mesh with morph targets on that node takes.
TEST_F(Animator3DTest, ReadsTheMorphWeightsThatItsClipKeys) {
    // clang-format off
    fixture.runLua(R"(
        smile = animation3d.newTrack({target = 'Hips', property = 'weights', type = 'weights', times = {0, 1}, values = {0, 1, 1, 0}})
        animator:addClip(animation3d.newClip({name = 'smile', tracks = {smile}}))
        animator.clip = 'smile'
        animator.paused = true
        animator.time = 0.5
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("local weights = animator:morphWeights(character:find('Hips')) return string.format('%d %.2f %.2f %d', #weights, weights[1], weights[2], #animator:morphWeights(character))"), "2 0.50 0.50 0");
}

// A track whose property names a property of a component of a node of the subtree writes it in every update, and refuses a property that the component lacks when its clip starts.
TEST_F(Animator3DTest, WritesThePropertiesOfComponentsThatItsClipKeys) {
    // clang-format off
    fixture.runLua(R"(
        nodes = require('haylen.nodes')
        nodes.addComponentType({name = 'glow', dimensions = {3}, properties = {level = 0, mood = 'calm', on = false}, run = function() end})
        glow = character:find('Hips'):addComponent('glow')
        animator:addClip(animation3d.newClip({name = 'shine', tracks = {
            animation3d.newTrack({target = 'Hips', property = 'glow.level', times = {0, 1}, values = {0, 2}}),
            animation3d.newTrack({target = 'Hips', property = 'glow.mood', type = 'string', interpolation = 'step', times = {0, 0.5}, strings = {'calm', 'bright'}}),
            animation3d.newTrack({target = 'Hips', property = 'glow.on', type = 'boolean', interpolation = 'step', times = {0, 0.25}, values = {0, 1}}),
        }}))
        animator.clip = 'shine'
        animator.paused = true
        animator.time = 0.5
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return string.format('%.2f %s %s', glow:get('level'), glow:get('mood'), tostring(glow:get('on')))"), "1.00 bright true");

    fixture.runLua("animator:addClip(animation3d.newClip({name = 'dim', tracks = {animation3d.newTrack({target = 'Hips', property = 'glow.size', times = {0}, values = {1}})}}))");
    EXPECT_EQ(lua("local ok, message = pcall(function() animator.clip = 'dim' end) return message:match('The clip .*')"), "The clip \"dim\" keys the property \"size\" of the \"glow\" component of \"Hips\", which the component lacks.");

    // The clip that played goes on after the refusal.
    fixture.runLua("animator.paused = false");
    fixture.frames(15);
    EXPECT_EQ(lua("return animator.clip .. string.format(' %.2f', glow:get('level'))"), "shine 1.50");
}

// An animator joins the snapshots as a part, which takes its clip and its time back to a step.
TEST_F(Animator3DTest, RollsBackItsClipAndTimeThroughTheSnapshots) {
    // clang-format off
    fixture.runLua(R"(
        snapshots = require('haylen.snapshots')
        snapshots.add('animator', animator)
        animator:addClip(walk)
        animator.loop = 'loop'
    )");
    // clang-format on
    fixture.frames(10);
    fixture.runLua("saved = snapshots.save(0) time = animator.time");
    fixture.frames(20);
    EXPECT_EQ(lua("snapshots.restore(0) return tostring(animator.time == time) .. ' ' .. tostring(snapshots.save(0) == saved) .. ' ' .. animator.clip"), "true true walk");
}

// The events of an animator reach listeners with owners once the update of every animator of the frame ends.
TEST_F(Animator3DTest, ReportsEventsToOwnedListeners) {
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        owner = {}
        animator:on('event', function(event) heard[#heard + 1] = event.name .. ':' .. tostring(character:find('Hips').y >= 0.25) end, {owner = owner})
        animator:on('complete', function(event) heard[#heard + 1] = 'complete:' .. event.name end, {owner = owner})
        animator:addClip(walk)
    )");
    // clang-format on
    fixture.frames(70);
    EXPECT_EQ(lua("return table.concat(heard, ' ') .. ' ' .. tostring(animator.finished)"), "step:true complete:walk true");

    // A clip that ended plays again from its first frame, with its events and its end.
    fixture.runLua("heard = {} animator.clip = 'walk' animator.time = 0");
    fixture.frames(70);
    EXPECT_EQ(lua("return table.concat(heard, ' ') .. ' ' .. tostring(animator.finished)"), "step:true complete:walk true");

    fixture.runLua("heard = {} owner = nil collectgarbage() collectgarbage() animator.time = 0");
    fixture.frames(30);
    EXPECT_EQ(lua("return #heard"), "0");
    EXPECT_NE(lua("animator:on('loop', function() end)").find("The animator has no event \"loop\". Its events are \"event\" and \"complete\"."), std::string::npos);
    EXPECT_NE(lua("animator.loop = 'sometimes'").find("unknown value 'sometimes'"), std::string::npos);
}

// Layers go over the clip of an animator with their weights and masks, and fade between weights over seconds.
TEST_F(Animator3DTest, PutsLayersOverItsClip) {
    // clang-format off
    fixture.runLua(R"(
        lift = animation3d.newClip({name = 'lift', tracks = {animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 1, 0, 0, 1, 0}})}})
        animator.skeleton = arm
        animator.loop = 'loop'
        animator:addClip(walk)
        animator:addClip(lift)
        animator:addLayer('lift', {clip = 'lift', weight = 0.5, mask = {Hand = 1}})
    )");
    // clang-format on
    fixture.frames(30);
    EXPECT_EQ(lua("local place = animator:modelMatrix('Hand'):translation() return string.format('%.2f %.2f %s', place.x, place.y, table.concat(animator.layers, ','))"), "0.75 0.50 lift");
    fixture.runLua("animator:fadeLayer('lift', 0, 0.5)");
    fixture.frames(15);
    EXPECT_EQ(lua("return string.format('%.2f', animator:layerWeight('lift'))"), "0.25");
    EXPECT_EQ(lua("animator:removeLayer('lift') return #animator.layers"), "0");

    EXPECT_NE(lua("animator:addLayer('wave', {clip = 'wave'})").find("holds no clip named \"wave\" for the layer \"wave\""), std::string::npos);
    EXPECT_NE(lua("animator:addLayer('lift', {clip = 'lift', mode = 'mix'})").find("mix"), std::string::npos);
    EXPECT_NE(lua("animator:addLayer('lift', {clip = 'lift', mask = {'Hand'}})").find("The mask of a layer is a table of the weights of bones by their names"), std::string::npos);
    EXPECT_NE(lua("animator:addLayer('lift', {clip = 'lift', volume = 1})").find("Unknown option \"volume\"."), std::string::npos);
}

// An animator crossfades from the clip that plays, or shows a moment of a crossfade between two clips that it names while it is paused.
TEST_F(Animator3DTest, CrossfadesFromOneClipToAnother) {
    fixture.runLua("animator.skeleton = arm animator:addClip(walk) animator:addClip(walk:renamed('run')) animator.loop = 'loop' animator:crossfade('run', {seconds = 0.5, curve = 'sineInOut', sync = true})");
    EXPECT_EQ(lua("return animator.clip .. ' ' .. tostring(animator.crossfading)"), "run true");
    fixture.frames(40);
    EXPECT_EQ(lua("return tostring(animator.crossfading)"), "false");
    fixture.runLua("animator.paused = true animator:crossfade('walk', {seconds = 1, elapsed = 0.25, time = 1, from = 'run', fromTime = 0})");
    fixture.frames(1);
    EXPECT_EQ(lua("return string.format('%.2f', animator:modelMatrix('Hand'):translation().x)"), "1.25");
    EXPECT_NE(lua("animator:crossfade('walk', {length = 1})").find("Unknown option \"length\"."), std::string::npos);
    EXPECT_NE(lua("animator:crossfade('walk', {seconds = 1, elapsed = 2})").find("must be from 0 to its 1 seconds"), std::string::npos);
}

// The speed of an animator moves evenly to the speed of a change over its seconds, or at once without them.
TEST_F(Animator3DTest, ChangesItsSpeedOverSeconds) {
    fixture.runLua("animator.loop = 'loop' animator:addClip(walk) animator.clip = 'walk' animator:fadeSpeed(-1, 0.5)");
    fixture.frames(15);
    EXPECT_EQ(lua("return string.format('%.2f', animator.speed)"), "0.00");
    EXPECT_EQ(lua("animator:fadeSpeed(2) return string.format('%.1f', animator.speed)"), "2.0");
    EXPECT_NE(lua("animator:fadeSpeed(1, -1)").find("changes over a finite number of seconds from zero"), std::string::npos);
}

// A layer that syncs keeps to the share of a pass of the clip of the animator, and a clip of "once" lets go of the bones at its end without holding.
TEST_F(Animator3DTest, KeepsLayersInStepAndLetsGoWithoutHolding) {
    // clang-format off
    fixture.runLua(R"(
        reach = animation3d.newClip({name = 'reach', tracks = {animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 0.5}, values = {0, 0, 0, 1, 0, 0}})}})
        stride = animation3d.newClip({name = 'stride', tracks = {animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 1, 0, 0}})}})
        animator.skeleton = arm
        animator.loop = 'loop'
        animator:addClip(reach)
        animator:addClip(stride)
        animator.clip = 'stride'
        animator:addLayer('reach', {clip = 'reach', sync = true})
    )");
    // clang-format on
    fixture.frames(24);
    EXPECT_EQ(lua("return string.format('%.2f', animator:modelMatrix('Hand'):translation().x)"), "0.40");
    EXPECT_EQ(lua("animator:removeLayer('reach') animator.loop = 'once' animator.holding = false return tostring(animator.holding)"), "false");
    fixture.frames(60);
    EXPECT_EQ(lua("return string.format('%s %.2f', tostring(animator.finished), animator:modelMatrix('Hand'):translation().x)"), "true 0.00");
}

// The root motion of an animator carries its node by the walk of the root bone, or leaves the node to the app, which reads the motion of each update.
TEST_F(Animator3DTest, CarriesItsNodeByTheRootMotion) {
    // clang-format off
    fixture.runLua(R"(
        stride = animation3d.newClip({name = 'stride', tracks = {animation3d.newTrack({target = 'Root', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 0, 0, -2}})}})
        animator.skeleton = arm
        animator.loop = 'loop'
        animator:addClip(stride)
        animator.rootMotion = {bone = 'Root'}
        animator.clip = 'stride'
    )");
    // clang-format on
    fixture.frames(30);
    EXPECT_EQ(lua("return string.format('%.2f %.2f %s %s', character.z, animator:modelMatrix('Root'):translation().z, animator.rootMotion.bone, tostring(animator.rootMotion.moveNode))"), "-1.00 0.00 Root true");
    EXPECT_EQ(lua("animator.rootMotion = {bone = 'Root', moveNode = false} return string.format('%.2f', character.z)"), "-1.00");
    fixture.frames(1);
    EXPECT_EQ(lua("local delta = animator.rootDelta return string.format('%.2f %.3f %.3f', character.z, delta.position.z, delta.turn)"), "-1.00 -0.033 0.000");
    EXPECT_EQ(lua("local ok, message = pcall(function() animator.rootMotion = {bone = 'Tail'} end) return message:match('The skeleton .*')"), "The skeleton of the animator of \"Character\" has no bone \"Tail\", which its root motion names.");
    EXPECT_EQ(lua("animator.rootMotion = nil return tostring(animator.rootMotion)"), "nil");
}

// A group of animators plays, pauses and speeds its animators together, and an animator that joins late moves in step with them.
TEST_F(Animator3DTest, ControlsAGroupOfAnimatorsTogether) {
    // clang-format off
    fixture.runLua(R"(
        stride = animation3d.newClip({name = 'stride', tracks = {animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 1, 0, 0}})}})
        other = animation3d.animator(tree:add({name = 'Other'}):addComponent('animator3d', {}))
        for _, member in ipairs({animator, other}) do
            member.skeleton = arm
            member:addClip(stride)
        end
        group = animation3d.newAnimatorGroup()
        group:add(animator)
        group.loop = 'loop'
        group.clip = 'stride'
        group.speed = 2
    )");
    // clang-format on
    fixture.frames(15);
    EXPECT_EQ(lua("group:add(other) return string.format('%d %.2f %.2f %s %s', #group.animators, other.time, group.time, tostring(group.paused), group.loop)"), "2 0.50 0.50 nil loop");
    EXPECT_EQ(lua("group.clip = 'stride' other.clip = 'stride' return string.format('%.2f %.2f', other.time, group.time)"), "0.50 0.50");
    EXPECT_EQ(lua("group.paused = true return tostring(other.paused)"), "true");
    EXPECT_EQ(lua("local ok, message = pcall(function() group.clip = 'run' end) return message:match('An animator .*')"), "An animator of the group holds no clip named \"run\". Add the clip to every animator of the group first.");
    EXPECT_EQ(lua("group:remove(other) return #group.animators"), "1");
}

// A script node blends layers by the weights that its function returns once in every frame, as a list or as the share of the second of two inputs, until its owner ends.
TEST_F(Animator3DTest, BlendsLayersByTheWeightsOfScriptNodes) {
    // clang-format off
    fixture.runLua(R"(
        low = animation3d.newClip({name = 'low', tracks = {animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 0, 0, 0}})}})
        high = animation3d.newClip({name = 'high', tracks = {animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 2, 0, 0, 2, 0}})}})
        animator.skeleton = arm
        animator:addClip(low)
        animator:addClip(high)
        animator:addLayer('low', {clip = 'low', weight = 0})
        animator:addLayer('high', {clip = 'high', weight = 0})
        owner = {}
        calls = 0
        result = 0.25
        animator:addScriptNode('gait', {
            inputs = {'low', 'high'},
            evaluate = function(target, dt)
                calls = calls + 1
                heard = target == animator and dt > 0
                return result
            end,
        }, {owner = owner})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return string.format('%d %s %.2f', calls, tostring(heard), animator:modelMatrix('Hand'):translation().y)"), "1 true 0.50");
    fixture.runLua("result = {1, 3}");
    fixture.frames(1);
    EXPECT_EQ(lua("return string.format('%.2f %.2f', animator:layerWeight('high'), animator:modelMatrix('Hand'):translation().y)"), "0.75 1.50");

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(2);
    EXPECT_EQ(lua("return calls"), "2");

    EXPECT_NE(lua("animator:addScriptNode('gait', {inputs = {'low', 'high'}})").find("The script node \"gait\" needs the option \"evaluate\""), std::string::npos);
    EXPECT_NE(lua("animator:addScriptNode('gait', {inputs = {'low', 'run'}, evaluate = function() return 1 end})").find("weighs the layer \"run\", which its animator lacks."), std::string::npos);
    EXPECT_NE(lua("animator:addScriptNode('gait', {inputs = {'low'}, speed = 1})").find("Unknown option \"speed\"."), std::string::npos);

    // A result that is no list of a weight for each input stops the app with the name of the node.
    fixture.runLua("animator:addScriptNode('stride', {inputs = {'low', 'high'}, evaluate = function() return {1, 'fast'} end})");
    fixture.frames(1);
    const core::AppError* error = fixture.engine().getError();
    ASSERT_NE(error, nullptr);
    EXPECT_NE(std::string(error->what()).find("The script node \"stride\" returned no weight."), std::string::npos);
}

// A clone of the node holds an animator with the same clips at the same time, and a handle of a removed animator refuses every member but `valid`.
TEST_F(Animator3DTest, ClonesAndRefuses) {
    fixture.runLua("animator:addClip(walk)");
    fixture.frames(15);
    EXPECT_EQ(lua("local copy = animation3d.animator(character:clone():component('animator3d')) return string.format('%.2f %d %s', copy.time, #copy.clips, tostring(copy == animator))"), "0.25 1 false");

    EXPECT_NE(lua("animator.clip = 'run'").find("holds no clip named \"run\". Add the clip to the animator first."), std::string::npos);
    EXPECT_NE(lua("animator:addClip(walk)").find("holds a clip named \"walk\" already."), std::string::npos);
    EXPECT_NE(lua("animator:modelMatrix('Hand')").find("The animator has no skeleton, so it has no pose."), std::string::npos);
    EXPECT_NE(lua("character:find('Hips'):addComponent('animator3d', {volume = 1})").find("The \"animator3d\" component has no property \"volume\"."), std::string::npos);
    EXPECT_NE(lua("component:set('loop', 'twice')").find("The property \"loop\" of the \"animator3d\" component takes the name of one of its values."), std::string::npos);
    EXPECT_EQ(lua("component:remove() return tostring(animator.valid)"), "false");
    EXPECT_NE(lua("return animator.time").find("holds no \"animator3d\" component."), std::string::npos);
}

// The handle of an animator ends with its node, and with the world that holds the node, and a use after that says what is gone.
TEST_F(Animator3DTest, EndsWithItsNodeAndItsWorld) {
    fixture.runLua("animator:addClip(walk) other = animation3d.animator(tree:add({name = 'Other'}):addComponent('animator3d')) character:destroy()");
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(animator.valid) .. ' ' .. tostring(other.valid)"), "false true");
    EXPECT_NE(lua("return animator.time").find("The node was destroyed."), std::string::npos);
    EXPECT_NE(lua("animator.clip = 'walk'").find("The node was destroyed."), std::string::npos);

    fixture.runLua("nodesWorld:destroy() tree = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(other.valid)"), "false");
    EXPECT_EQ(lua("return tostring(pcall(function() return other.time end))"), "false");
}

// An animator plays the tracks and the blend nodes that plugins add in C++, which a script names in the tracks of its clips and in the blend of the animator.
class Animator3DPluginsTest : public ::testing::Test {
  protected:
    class Glow final : public haylen::animation::TrackProvider {
      public:
        void apply(const haylen::animation::TrackClient::Sample& sample) override {
            ++samples;
            target = sample.target;
            value = sample.value.x;
        }

        [[nodiscard]] haylen::math::Vec4 getRest(std::uint64_t, std::uint64_t, std::string_view) override {
            return {};
        }

        int samples = 0;
        std::string target;
        float value = 0.0F;
    };

    class Stride final : public haylen::animation::BlendNodeProvider {
      public:
        void evaluate(const haylen::animation::BlendNodeClient::Step& step) override {
            const varn::dataview::DataView view = varn::dataview::DataView::share(step.weights);
            const std::span<float> weights(reinterpret_cast<float*>(view.data()), step.count);
            weights[0] = 1.0F - step.parameter.x;
            weights[1] = step.parameter.x;
        }
    };

    Animator3DPluginsTest() {
        haylen::core::Engine& engine = fixture.engine();
        engine.getClient<haylen::animation::TracksClient>().add("test.glow", glow.getClient(), test::Owners::make(engine));
        engine.getClient<haylen::animation::BlendNodesClient>().add("test.stride", stride.getClient(), test::Owners::make(engine));
    }

    // The engine keeps the entries of the owner 0 until it stops, so the providers outlive it.
    Glow glow;
    Stride stride;
    test::LuaFixture fixture;
};

TEST_F(Animator3DPluginsTest, BlendsLayersAndHandsTracksTheirValuesFromLua) {
    // clang-format off
    fixture.runLua(R"(
        animation3d = require('haylen.animation3d')
        nodes3d = require('haylen.nodes3d')
        tree = nodes3d.tree(require('haylen.nodes').newWorld())
        animator = animation3d.animator(tree:add({name = 'Hero'}):addComponent('animator3d', {paused = true}))
        animator.skeleton = animation3d.newSkeleton({{name = 'Root'}, {name = 'Hand', parent = 1}})
        animator:addClip(animation3d.newClip({name = 'glowing', tracks = {animation3d.newTrack({target = 'Aura', property = 'test.glow', type = 'number', times = {0, 1}, values = {0, 1}})}}))
        animator:addClip(animation3d.newClip({name = 'walk', tracks = {animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 1, 0, 0, 1, 0}})}}))
        animator:addClip(animation3d.newClip({name = 'run', tracks = {animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 1, 0, 0, 1}})}}))
        animator.clip = 'glowing'
        animator.time = 0.5
        animator:addLayer('walk', {clip = 'walk', weight = 0})
        animator:addLayer('run', {clip = 'run', weight = 0})
        animator.blend = {node = 'test.stride', layers = {'walk', 'run'}}
        animator.blendParameter = {x = 0.25, y = 0}
    )");
    // clang-format on
    fixture.frames(1);

    // The track hears the middle of its keys, and the blend node shows the walk three quarters and the run a quarter.
    EXPECT_GT(glow.samples, 0);
    EXPECT_EQ(glow.target, "Aura");
    EXPECT_NEAR(glow.value, 0.5F, 1e-5F);
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f', animator:layerWeight('walk'), animator:layerWeight('run'))"), "0.75 0.25");
    EXPECT_EQ(fixture.lua("local blend = animator.blend return blend.node .. ' ' .. table.concat(blend.layers, ',') .. ' ' .. animator.blendParameter.x"), "test.stride walk,run 0.25");

    EXPECT_NE(fixture.lua("animator.blend = {node = 'test.hop', layers = {'walk'}}").find(R"(No blend node is named "test.hop". Add the plugin that provides it to the app.)"), std::string::npos);
    EXPECT_NE(fixture.lua("animator.blend = {node = 'test.stride', layer = {'walk'}}").find(R"(Unknown option "layer".)"), std::string::npos);
    EXPECT_NE(fixture.lua("animator:addClip(animation3d.newClip({name = 'words', tracks = {animation3d.newTrack({target = 'Aura', property = 'test.glow', type = 'string', interpolation = 'step', times = {0}, strings = {'bright'}})}}))").find(R"(keys the animation track "test.glow" with keys of the type "string")"), std::string::npos);
    EXPECT_EQ(fixture.lua("animator.blend = nil return tostring(animator.blend)"), "nil");
}

} // namespace haylen::lua::animation3d
