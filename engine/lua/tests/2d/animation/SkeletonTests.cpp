#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "support/LuaFixture.hpp"
#include "support/SkeletonFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::animation2d {

class SkeletonLuaTest : public ::testing::Test {
  protected:
    [[nodiscard]] static test::LuaFixture makeFixture() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 96, 0xFFFFFFFFU);
        return test::LuaFixture({{"content/hero.json", test::SkeletonFiles::kAtlas}, {"content/hero.png", std::string(image.begin(), image.end())}, {"content/hero.skeleton", test::SkeletonFiles::kSkeleton}});
    }
};

TEST_F(SkeletonLuaTest, PosesAndDrawsSkeletonsThroughAnimators) {
    test::LuaFixture fixture = makeFixture();
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        animation2d = require('haylen.animation2d')
        assets = require('haylen.assets')
        local skeleton = assets.load('hero.skeleton')
        hero = animation2d.newPose(skeleton, {x = 200, y = 300, skin = 'sword'})
        animator = animation2d.newAnimator(hero)
        heard = {}
        animator:on('event', function(event) heard[#heard + 1] = string.format('%s %.1f %s %d', event.name, event.time, event.data.foot, event.data.weight) end, {owner = animator})
        animator:play('wave')
        animator:update(0.6)
        local bone = hero:bone('lower')
        local x, y = hero:point('tip')
        return #skeleton.bones .. ' ' .. table.concat(skeleton.clips, ',') .. ' ' .. hero.skin .. ' ' .. string.format('%.1f %.1f', bone.worldX, x) .. ' ' .. table.concat(heard, ',') .. ' ' .. animator:layerClip(1)
    )"), "5 flap,lift,wave sword 234.3 258.5 step 0.5 left 2 wave");
    // clang-format on
    EXPECT_EQ(fixture.lua("animator:play('lift', {fade = 0.2, loop = 'once'}) hero:setIkTarget('reach', 220, 250) hero:setIkMix('reach', 1) animator:update(0.1) local bounds = hero:bounds() return tostring(bounds.width > 0) .. ' ' .. hero.skeleton:duration('lift')"), "true 1.0");
    EXPECT_EQ(fixture.lua("animator:play('flap', {layer = 2}) animator:setLayerWeight(2, 0.25) animator:setLayerTime(2, 0.5) return animator:layerWeight(2) .. ' ' .. animator:layerTime(2) .. ' ' .. animator:layerWeight(3)"), "0.25 0.5 1.0");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animator.play, animator, 'fly') return message:match('The skeleton.*')"), "The skeleton has no clip \"fly\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animator.on, animator, 'frame', function() end) return message:match('The .*')"), "The animator has no event \"frame\". Its events are \"event\" and \"complete\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animation2d.newSkeleton, {bones = {{name = 'root', x = 'left'}}}, assets.load('hero.json', 'spriteAtlas2d')) return message:match('The key.*')"), "The key \"bones[0].x\" of \"animation2d.newSkeleton\" needs a number, not \"left\".");
}

TEST_F(SkeletonLuaTest, RollsBackTheLayersOfAnAnimatorThroughTheSnapshots) {
    test::LuaFixture fixture = makeFixture();
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        animation2d = require('haylen.animation2d')
        snapshots = require('haylen.snapshots')
        hero = animation2d.newPose(require('haylen.assets').load('hero.skeleton'))
        animator = animation2d.newAnimator(hero)
        snapshots.add('animators', animator)
        animator:play('wave')
        snapshots.save(0)
        animator:update(0.3)
        animator:play('lift', {fade = 0.2})
        animator:update(0.1)
        local ahead = snapshots.save(1)
        snapshots.restore(0)
        local first = animator:layerClip(1) .. ' ' .. animator:layerTime(1)
        animator:update(0.3)
        animator:play('lift', {fade = 0.2})
        animator:update(0.1)
        return first .. ' ' .. tostring(snapshots.save(1) == ahead) .. ' ' .. animator:layerClip(1)
    )"), "wave 0.0 true lift");
    // clang-format on
}

TEST_F(SkeletonLuaTest, PlaysOneClipIntoAPose) {
    test::LuaFixture fixture = makeFixture();
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local animation2d = require('haylen.animation2d')
        local skeleton = require('haylen.assets').load('hero.skeleton')
        local player = animation2d.newClipPlayer(skeleton, 'wave', {loop = 'once'})
        local ends = {}
        player:on('complete', function(event) ends[#ends + 1] = event.name .. ' ' .. event.time end)
        player:update(2)
        local pose = animation2d.newPose(skeleton)
        player:sample(pose)
        return tostring(player.finished) .. ' ' .. table.concat(ends, ',') .. ' ' .. player.loop .. ' ' .. player.clip .. ' ' .. string.format('%.1f', math.abs(pose:bone('upper').rotation))
    )"), "true wave 1.0 once wave 0.0");
    // clang-format on
}

} // namespace haylen::lua::animation2d
