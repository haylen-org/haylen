#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "haylen/2d/animation/Skeletons2DClient.hpp"
#include "haylen/2d/animation/SpriteAtlases2DClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Runtime.hpp"
#include "support/LuaFixture.hpp"
#include "support/SkeletonFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::animation2d {

class Skeleton2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static test::LuaFixture makeFixture() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 96, 0xFFFFFFFFU);
        return test::LuaFixture({{"content/hero.json", test::SkeletonFiles::kAtlas}, {"content/hero.png", std::string(image.begin(), image.end())}, {"content/hero.skeleton2d", test::SkeletonFiles::kSkeleton}});
    }

    // A method of a plugin that takes the object of a script by a handle of its service and hands the object of the handle back.
    template <typename Client> static int share(lua_State* L) {
        const auto client = Runtime::getEngine(L).getClient<Client>();
        ContractValues::pushInstance(L, client.getInstance(client.fromInstance(ContractValues::readInstance(L, 1), 0)));
        return 1;
    }
};

TEST_F(Skeleton2DTest, PosesSkeletonsThroughClipPlayers) {
    test::LuaFixture fixture = makeFixture();
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        animation2d = require('haylen.animation2d')
        assets = require('haylen.assets')
        local skeleton = assets.load('hero.skeleton2d')
        hero = animation2d.newPose(skeleton, {x = 200, y = 300, skin = 'sword'})
        player = animation2d.newClipPlayer(skeleton, 'wave')
        heard = {}
        player:on('event', function(event) heard[#heard + 1] = string.format('%s %.1f %s %d', event.name, event.time, event.data.foot, event.data.weight) end, {owner = player})
        player:update(0.6)
        player:sample(hero)
        local bone = hero:bone('lower')
        local x, y = hero:point('tip')
        return #skeleton.bones .. ' ' .. table.concat(skeleton.clips, ',') .. ' ' .. hero.skin .. ' ' .. string.format('%.1f %.1f', bone.worldX, x) .. ' ' .. table.concat(heard, ',') .. ' ' .. player.clip
    )"), "5 flap,lift,wave sword 234.3 258.5 step 0.5 left 2 wave");
    // clang-format on
    EXPECT_EQ(fixture.lua("hero:setIkTarget('reach', 220, 250) hero:setIkMix('reach', 1) hero:setRest() hero:computeWorldTransforms() local bounds = hero:bounds() return tostring(bounds.width > 0) .. ' ' .. hero.skeleton:duration('lift')"), "true 1.0");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animation2d.newClipPlayer, hero.skeleton, 'fly') return message:match('The skeleton.*')"), "The skeleton has no clip \"fly\".");

    // A target that the pose stops naming gives the constraint back its target bone, which stands at the same place.
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local tip = function() local x, y = hero:point('tip') return string.format('%.1f %.1f', x, y) end
        local reached = tip()
        hero:clearIkTarget('reach')
        hero:computeWorldTransforms()
        local bone = tip()
        hero:setIkTarget('reach', 300, 300)
        hero:computeWorldTransforms()
        return tostring(bone ~= reached) .. ' ' .. tostring(tip() == bone)
    )"), "true true");
    // clang-format on
    EXPECT_EQ(fixture.lua("hero:setAttachment('tip', nil) local hidden = hero:point('tip') hero:setAttachment('tip', 'tip') return tostring(hidden) .. ' ' .. tostring(hero:point('tip') ~= nil)"), "nil true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(hero.setAttachment, hero, 'wing', 'tip') return message:match('The skeleton.*')"), "The skeleton has no slot \"wing\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(hero.setAttachment, hero, 'tip', 'spark') return message:match('The slot.*')"), "The slot \"tip\" has no attachment \"spark\" in the skin \"sword\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animation2d.newSkeleton, {bones = {{name = 'root', x = 'left'}}}, assets.load('hero.json', 'spriteAtlas2d')) return message:match('The key.*')"), "The key \"bones[0].x\" of \"animation2d.newSkeleton\" needs a number, not \"left\".");
}

TEST_F(Skeleton2DTest, PlaysOneClipIntoAPose) {
    test::LuaFixture fixture = makeFixture();
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local animation2d = require('haylen.animation2d')
        local skeleton = require('haylen.assets').load('hero.skeleton2d')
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

// A player that follows the share of another keeps step with it and reports the events that it passes.
TEST_F(Skeleton2DTest, FollowsTheShareOfAnotherPlayer) {
    test::LuaFixture fixture = makeFixture();
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local animation2d = require('haylen.animation2d')
        local skeleton = require('haylen.assets').load('hero.skeleton2d')
        local lead, follower = animation2d.newClipPlayer(skeleton, 'lift'), animation2d.newClipPlayer(skeleton, 'wave')
        local heard = {}
        follower:on('event', function(event) heard[#heard + 1] = event.name end)
        for _, step in ipairs({0.4, 0.2}) do
            lead:update(step)
            follower:follow(lead.share)
        end
        return string.format('%.1f %.1f %.1f %s', follower.share, follower.time, follower.elapsed, table.concat(heard, ' '))
    )"), "0.6 0.6 0.6 step");
    // clang-format on
}

// A clip player adds its clip to a pose as its difference from the rest pose, by the share it is given.
TEST_F(Skeleton2DTest, AddsAClipToAPose) {
    test::LuaFixture fixture = makeFixture();
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local animation2d = require('haylen.animation2d')
        local skeleton = require('haylen.assets').load('hero.skeleton2d')
        local player = animation2d.newClipPlayer(skeleton, 'wave')
        player:update(0.5)
        local pose = animation2d.newPose(skeleton)
        player:sample(pose)
        player:sampleAdditive(pose, 0.5)
        return string.format('%.1f', math.deg(pose:bone('upper').rotation))
    )"), "22.5");
    // clang-format on
}

// A bone mask weighs the bones of one skeleton, and a clip player samples a clip through it into a pose of that skeleton alone.
TEST_F(Skeleton2DTest, SamplesAClipThroughABoneMask) {
    test::LuaFixture fixture = makeFixture();
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local animation2d = require('haylen.animation2d')
        local skeleton = require('haylen.assets').load('hero.skeleton2d')
        local mask = animation2d.newBoneMask(skeleton, {upper = 1, body = 0.5})
        local player = animation2d.newClipPlayer(skeleton, 'lift', {loop = 'once'})
        player:update(2)
        local pose = animation2d.newPose(skeleton)
        player:sample(pose, 1, mask)
        return string.format('%.1f %.1f %.1f %s', pose:bone('body').y, mask:weight('body'), mask:weight('lower'), tostring(mask.skeleton == skeleton))
    )"), "-37.0 0.5 0.0 true");
    // clang-format on
    EXPECT_NE(fixture.lua("local animation2d = require('haylen.animation2d') return select(2, pcall(animation2d.newBoneMask, require('haylen.assets').load('hero.skeleton2d'), {upper = 2}))").find("The weight of the bone \"upper\" in the bone mask must be from 0 to 1, while it was given 2."), std::string::npos);
}

// A plugin of any language hands a script the same skeleton and atlas that it took from one.
TEST_F(Skeleton2DTest, SharesSkeletonsAndAtlasesWithPlugins) {
    test::LuaFixture fixture = makeFixture();
    lua_register(fixture.lua(), "shareSkeleton", &Binding::native<&share<haylen::animation2d::Skeletons2DClient>>);
    lua_register(fixture.lua(), "shareAtlas", &Binding::native<&share<haylen::animation2d::SpriteAtlases2DClient>>);
    fixture.runLua("assets = require('haylen.assets') skeleton = assets.load('hero.skeleton2d') atlas = assets.load('hero.json', 'spriteAtlas2d')");
    EXPECT_EQ(fixture.lua("return tostring(shareSkeleton(skeleton) == skeleton) .. ' ' .. tostring(shareAtlas(atlas) == atlas)"), "true true");
    EXPECT_NE(fixture.lua("return shareSkeleton(atlas)").find("The object is no skeleton."), std::string::npos);
}

} // namespace haylen::lua::animation2d
