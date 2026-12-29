#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/animation/BlendNodeProvider.hpp"
#include "haylen/animation/BlendNodesClient.hpp"
#include "haylen/animation/TrackProvider.hpp"
#include "haylen/animation/TracksClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/Vec4.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"
#include "support/SkeletonFiles.hpp"
#include "support/TestFiles.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::lua::animation2d {

// Runs the `animator2d` component of 2D nodes and its `Animator2D` handle from Lua on the headless engine.
class Animator2DTest : public ::testing::Test {
  protected:
    Animator2DTest() : fixture(makeFiles()) {}

    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            animation = require('haylen.animation')
            animation2d = require('haylen.animation2d')
            nodes2d = require('haylen.nodes2d')
            skeleton = require('haylen.assets').load('hero.skeleton2d')
            nodesWorld = require('haylen.nodes').newWorld()
            tree = nodes2d.tree(nodesWorld)
            hero = tree:add({name = 'Hero', x = 200, y = 300, components = {skeleton2d = {}}})
            component = hero:addComponent('animator2d', {clip = 'wave', loop = 'once'})
            animator = animation2d.animator(component)
        )");
        // clang-format on
    }

    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 96, 0xFFFFFFFFU);
        return {{"content/hero.json", test::SkeletonFiles::kAtlas}, {"content/hero.png", std::string(image.begin(), image.end())}, {"content/hero.skeleton2d", test::SkeletonFiles::kSkeleton}};
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// An animator waits for a skeleton, plays the clip it names on the pose of the skeleton, and its component holds the way it plays.
TEST_F(Animator2DTest, PlaysItsClipOnThePoseOfItsSkeleton) {
    EXPECT_EQ(lua("return tostring(animator.playing) .. ' ' .. animator.clip .. ' ' .. tostring(animator.pose)"), "false wave nil");
    fixture.runLua("animator.skeleton = skeleton animator.pose.skin = 'sword'");
    fixture.frames(30);
    EXPECT_EQ(lua("return string.format('%.2f %.1f %s %d', animator.time, math.deg(animator.pose:bone('upper').rotation), animator.pose.skin, #animator.skeleton.bones)"), "0.50 45.0 sword 5");
    EXPECT_EQ(lua("return string.format('%.0f %.0f', animator.pose:bone('upper').length, animator.pose:bone('body').length)"), "30 32");
    EXPECT_EQ(lua("animator.clip = 'wave' component:set('clip', 'wave') return string.format('%.2f', animator.time)"), "0.50");
    EXPECT_EQ(lua("return component:get('clip') .. ' ' .. string.format('%.2f', component:get('time')) .. ' ' .. animator.loop"), "wave 0.50 once");

    fixture.runLua("animator.paused = true component:set('speed', 2)");
    fixture.frames(5);
    EXPECT_EQ(lua("return string.format('%.2f %.1f', animator.time, animator.speed)"), "0.50 2.0");
    EXPECT_EQ(lua("animator.clip = nil return tostring(animator.clip) .. ' ' .. tostring(animator.playing)"), "nil false");
}

// An animator joins the snapshots as a part, which takes its clip, its crossfade, its layers and its pose back to a step.
TEST_F(Animator2DTest, RollsBackItsClipCrossfadeAndLayersThroughTheSnapshots) {
    // clang-format off
    fixture.runLua(R"(
        snapshots = require('haylen.snapshots')
        snapshots.add('animator', animator)
        animator.skeleton = skeleton
        animator:addLayer('flap', {clip = 'flap', weight = 0})
        graph = animation.newStateGraph({parameters = {lifting = false}, initial = 'wave', states = {wave = {clip = 'wave'}, lift = {clip = 'lift'}}, transitions = {{from = 'wave', to = 'lift', when = 'lifting', fade = 0.5}}})
        player = graph:newPlayer(animator)
    )");
    // clang-format on
    fixture.frames(10);
    fixture.runLua("player:set('lifting', true) player:update(0) animator:fadeLayer('flap', 1, 0.5)");
    fixture.frames(10);
    fixture.runLua("saved = snapshots.save(0) time = animator.time weight = animator:layerWeight('flap') rotation = animator.pose:bone('upper').rotation");
    fixture.frames(40);
    EXPECT_EQ(lua("snapshots.restore(0) return table.concat({tostring(animator.time == time), tostring(animator:layerWeight('flap') == weight), tostring(animator.pose:bone('upper').rotation == rotation), tostring(snapshots.save(0) == saved), animator.clip}, ' ')"), "true true true true lift");
}

// The events of an animator reach listeners with owners once the update of every animator of the frame ends.
TEST_F(Animator2DTest, ReportsEventsToOwnedListeners) {
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        owner = {}
        animator:on('event', function(event) heard[#heard + 1] = string.format('%s %.1f %s', event.name, event.time, event.data.foot) end, {owner = owner})
        animator:on('complete', function(event) heard[#heard + 1] = 'complete:' .. event.name end, {owner = owner})
        animator.skeleton = skeleton
    )");
    // clang-format on
    fixture.frames(70);
    EXPECT_EQ(lua("return table.concat(heard, ',') .. ' ' .. tostring(animator.finished)"), "step 0.5 left,complete:wave true");

    // A clip that ended plays again from its first frame, with its events and its end.
    fixture.runLua("heard = {} animator.clip = 'wave' animator.time = 0");
    fixture.frames(70);
    EXPECT_EQ(lua("return table.concat(heard, ',') .. ' ' .. tostring(animator.finished)"), "step 0.5 left,complete:wave true");

    fixture.runLua("heard = {} owner = nil collectgarbage() collectgarbage() animator.time = 0");
    fixture.frames(40);
    EXPECT_EQ(lua("return #heard"), "0");
    EXPECT_NE(lua("animator:on('frame', function() end)").find("The animator has no event \"frame\". Its events are \"event\" and \"complete\"."), std::string::npos);
}

// Layers mix their clips over the clip of an animator by their weights, and fade between weights over seconds.
TEST_F(Animator2DTest, MixesLayersOverItsClip) {
    fixture.runLua("animator.skeleton = skeleton animator.loop = 'loop' animator:addLayer('lift', {clip = 'lift', weight = 0.5, loop = 'once'})");
    fixture.frames(70);
    EXPECT_EQ(lua("return string.format('%.1f %s', animator.pose:bone('body').y, table.concat(animator.layers, ','))"), "-37.0 lift");
    EXPECT_EQ(fixture.lua("local before = animator.speed animator:fadeSpeed(3) local now = animator.speed animator:fadeSpeed(before, 0) return now .. ' ' .. tostring(animator.speed == before)"), "3.0 true");
    fixture.runLua("animator:fadeLayer('lift', 0, 0.5)");
    fixture.frames(15);
    EXPECT_EQ(lua("return string.format('%.2f', animator:layerWeight('lift'))"), "0.25");
    EXPECT_EQ(lua("animator:removeLayer('lift') return #animator.layers"), "0");

    EXPECT_NE(lua("animator:addLayer('swim', {clip = 'swim'})").find("holds no clip named \"swim\" for the layer \"swim\"."), std::string::npos);
    EXPECT_NE(lua("animator:addLayer('lift', {clip = 'lift', volume = 1})").find("Unknown option \"volume\"."), std::string::npos);
    EXPECT_NE(lua("animator:addLayer('lift', {weight = 1})").find("its option \"clip\" names a clip of the skeleton of the animator."), std::string::npos);
}

// An additive layer adds the difference of its clip from the rest pose over the clip of the animator, so a wave over a wave turns the arm twice as far.
TEST_F(Animator2DTest, AddsTheClipOfAnAdditiveLayer) {
    fixture.runLua("animator.skeleton = skeleton animator:addLayer('again', {clip = 'wave', mode = 'additive'})");
    fixture.frames(30);
    EXPECT_EQ(lua("return string.format('%.1f', math.abs(math.deg(animator.pose:bone('upper').rotation)))"), "0.0");
}

// The mask of a layer names the bones it moves with their weights, so a layer of a lift on the arm leaves the body alone.
TEST_F(Animator2DTest, MovesOnlyTheBonesOfTheMaskOfALayer) {
    fixture.runLua("animator.skeleton = skeleton animator:addLayer('arm', {clip = 'lift', mask = {upper = 1}, loop = 'once'}) animator:addLayer('half', {clip = 'lift', mask = {body = 0.5}, loop = 'once'})");
    fixture.frames(70);
    EXPECT_EQ(lua("return string.format('%.1f', animator.pose:bone('body').y)"), "-37.0");

    EXPECT_NE(lua("animator:addLayer('tail', {clip = 'lift', mask = {tail = 1}})").find("The layer \"tail\" of the animator of \"Hero\" has a mask that cannot apply. The skeleton has no bone \"tail\", which the bone mask names."), std::string::npos);
    EXPECT_NE(lua("animator:addLayer('list', {clip = 'lift', mask = {'upper'}})").find("The mask of a layer is a table of the weights of bones by their names"), std::string::npos);
}

// A state graph plays on the clip of an animator or on one of its layers, and crossfades by the fade of each transition.
TEST_F(Animator2DTest, PlaysStateGraphsOnItsClipAndItsLayers) {
    // clang-format off
    fixture.runLua(R"(
        animator.skeleton = skeleton
        animator:addLayer('body', {clip = 'flap'})
        graph = animation.newStateGraph({parameters = {lifting = false}, initial = 'rest', states = {rest = {clip = 'flap'}, lift = {clip = 'lift'}}, transitions = {{from = 'rest', to = 'lift', when = 'lifting', fade = 0.25}}})
        layered = graph:newPlayer(animator, {layer = 'body'})
        layered:set('lifting', true)
        layered:update(0)
    )");
    // clang-format on
    fixture.frames(45);
    EXPECT_EQ(lua("return string.format('%.1f %s', animator.pose:bone('body').y, animator.clip)"), "-39.5 wave");
    EXPECT_EQ(lua("local player = graph:newPlayer(animator) return animator.clip .. ' ' .. tostring(animator.loop)"), "flap loop");
    EXPECT_NE(lua("graph:newPlayer(animator, {layer = 'legs'})").find("holds no layer named \"legs\"."), std::string::npos);
}

// A clone of the node holds an animator at the same time with the same layers, and a handle of a removed animator refuses every member but `valid`.
TEST_F(Animator2DTest, ClonesAndRefuses) {
    fixture.runLua("animator.skeleton = skeleton animator:addLayer('lift', {clip = 'lift'})");
    fixture.frames(15);
    EXPECT_EQ(lua("local copy = animation2d.animator(hero:clone():component('animator2d')) return string.format('%.2f %s %s %s', copy.time, table.concat(copy.layers, ','), tostring(copy == animator), tostring(copy.pose == animator.pose))"), "0.25 lift false false");

    EXPECT_NE(lua("animator.clip = 'run'").find("holds no clip named \"run\"."), std::string::npos);
    EXPECT_NE(lua("tree:add({}):addComponent('animator2d', {volume = 1})").find("The \"animator2d\" component has no property \"volume\"."), std::string::npos);
    EXPECT_NE(lua("component:set('loop', 'twice')").find("The property \"loop\" of the \"animator2d\" component takes the name of one of its values."), std::string::npos);
    EXPECT_EQ(lua("component:remove() return tostring(animator.valid)"), "false");
    EXPECT_NE(lua("return animator.time").find("holds no \"animator2d\" component."), std::string::npos);
}

// An animator plays the tracks and the blend nodes that plugins add in C++, which a script names in the clips of its skeleton and in the blend of the animator.
class Animator2DPluginsTest : public ::testing::Test {
  protected:
    class Glow final : public haylen::animation::TrackProvider {
      public:
        void apply(const haylen::animation::TrackClient::Sample& sample) override {
            ++samples;
            value = sample.value.x;
        }

        [[nodiscard]] haylen::math::Vec4 getRest(std::uint64_t, std::uint64_t, std::string_view) override {
            return {};
        }

        int samples = 0;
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

    Animator2DPluginsTest() : fixture(makeFiles()) {
        haylen::core::Engine& engine = fixture.engine();
        engine.getClient<haylen::animation::TracksClient>().add("test.glow", glow.getClient(), test::Owners::make(engine));
        engine.getClient<haylen::animation::BlendNodesClient>().add("test.stride", stride.getClient(), test::Owners::make(engine));
    }

    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 96, 0xFFFFFFFFU);
        return {{"content/hero.json", test::SkeletonFiles::kAtlas}, {"content/hero.png", std::string(image.begin(), image.end())}, {"content/glow.skeleton2d", test::SkeletonFiles::kGlowingSkeleton}};
    }

    // The engine keeps the entries of the owner 0 until it stops, so the providers outlive it.
    Glow glow;
    Stride stride;
    test::LuaFixture fixture;
};

TEST_F(Animator2DPluginsTest, BlendsLayersAndHandsTracksTheirValuesFromLua) {
    // clang-format off
    fixture.runLua(R"(
        animation2d = require('haylen.animation2d')
        nodes2d = require('haylen.nodes2d')
        tree = nodes2d.tree(require('haylen.nodes').newWorld())
        animator = animation2d.animator(tree:add({name = 'Hero'}):addComponent('animator2d', {clip = 'idle', paused = true}))
        animator.skeleton = require('haylen.assets').load('glow.skeleton2d')
        animator:addLayer('walk', {clip = 'walk', weight = 0})
        animator:addLayer('run', {clip = 'run', weight = 0})
        animator.blend = {node = 'test.stride', layers = {'walk', 'run'}}
        animator.blendParameter = {x = 0.25, y = 0}
    )");
    // clang-format on
    fixture.frames(1);

    // The walk shows three quarters over the idle at 0 and the run a quarter over both.
    EXPECT_GT(glow.samples, 0);
    EXPECT_NEAR(glow.value, 2.125F, 1e-5F);
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f %.3f', animator:layerWeight('walk'), animator:layerWeight('run'), animator.pose:channel('test.glow', 'aura').x)"), "0.75 0.25 2.125");
    EXPECT_EQ(fixture.lua("local blend = animator.blend return blend.node .. ' ' .. table.concat(blend.layers, ',') .. ' ' .. animator.blendParameter.x"), "test.stride walk,run 0.25");

    // A pose starts every channel at the rest that it is given.
    EXPECT_EQ(fixture.lua("local pose = animation2d.newPose(animator.skeleton) pose:setChannelRest('test.glow', 'aura', require('haylen.math').vec4(3, 1, 0, 0)) pose:setRest() return pose:channel('test.glow', 'aura').x .. ' ' .. pose:channel('test.glow', 'aura').y"), "3.0 1.0");

    EXPECT_NE(fixture.lua("animator.blend = {node = 'test.hop', layers = {'walk'}}").find(R"(No blend node is named "test.hop". Add the plugin that provides it to the app.)"), std::string::npos);
    EXPECT_NE(fixture.lua("animator.blend = {node = 'test.stride', layer = {'walk'}}").find(R"(Unknown option "layer".)"), std::string::npos);
    EXPECT_NE(fixture.lua("animator.pose:channel('test.glow', 'halo')").find(R"(No clip of the skeleton keys the target "halo" of the track "test.glow".)"), std::string::npos);
    EXPECT_EQ(fixture.lua("animator.blend = nil return tostring(animator.blend)"), "nil");
}

} // namespace haylen::lua::animation2d
