#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::animation3d {

// Runs the bone maps of `haylen.animation3d` from Lua on the headless engine and moves a clip from a skeleton named by the profile to one half its size with names of its own.
class BoneMap3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            animation3d = require('haylen.animation3d')
            Rig = {}
            function Rig.make(names, size)
                local bones = {}
                local layout = {
                    {'hips', nil, {0, 1, 0}}, {'spine', 1, {0, 0.2, 0}}, {'head', 2, {0, 0.5, 0}},
                    {'leftUpperArm', 2, {0.2, 0.4, 0}}, {'leftLowerArm', 4, {0.3, 0, 0}}, {'leftHand', 5, {0.3, 0, 0}},
                    {'rightUpperArm', 2, {-0.2, 0.4, 0}}, {'rightLowerArm', 7, {-0.3, 0, 0}}, {'rightHand', 8, {-0.3, 0, 0}},
                    {'leftUpperLeg', 1, {0.1, 0, 0}}, {'leftLowerLeg', 10, {0, -0.45, 0}}, {'leftFoot', 11, {0, -0.45, 0}},
                    {'rightUpperLeg', 1, {-0.1, 0, 0}}, {'rightLowerLeg', 13, {0, -0.45, 0}}, {'rightFoot', 14, {0, -0.45, 0}},
                }
                for index, bone in ipairs(layout) do
                    local place = bone[3]
                    bones[index] = {name = names(bone[1]), parent = bone[2], position = {place[1] * size, place[2] * size, place[3] * size}}
                end
                return animation3d.newSkeleton(bones)
            end
            function Rig.standard(name) return name end
            function Rig.prefixed(name) return 'mini.' .. name end
            tall = animation3d.newBoneMap(Rig.make(Rig.standard, 1))
            local mini = Rig.make(Rig.prefixed, 0.5)
            local bones = {}
            for _, humanoid in ipairs(animation3d.humanoidBones) do
                if mini:findBone('mini.' .. humanoid.name) then bones[humanoid.name] = 'mini.' .. humanoid.name end
            end
            small = animation3d.newBoneMap(mini, bones)
            local m = require('haylen.math')
            local up = m.fromAxisAngle(m.vec3(0, 0, 1), math.pi / 2)
            raise = animation3d.newClip({name = 'raise', tracks = {
                animation3d.newTrack({target = 'leftUpperArm', property = 'rotation', type = 'quat', times = {0, 1}, values = {0, 0, 0, 1, up.x, up.y, up.z, up.w}}),
                animation3d.newTrack({target = 'hips', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 1, 0, 0, 1, 2}}),
            }})
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// The profile lists its bones with their parents, and a map tells its skeleton and its bones by the names of the profile.
TEST_F(BoneMap3DTest, MapsTheBonesOfTheProfile) {
    EXPECT_EQ(lua("local first = animation3d.humanoidBones[1] local arm = animation3d.humanoidBones[19] return #animation3d.humanoidBones .. ' ' .. first.name .. ' ' .. tostring(first.parent) .. ' ' .. arm.name .. ' ' .. arm.parent .. ' ' .. tostring(arm.required)"), "55 hips nil leftUpperArm leftShoulder true");
    EXPECT_EQ(lua("return small.bones.leftHand .. ' ' .. small.skeleton.boneCount .. ' ' .. tostring(small.bones.jaw)"), "mini.leftHand 15 nil");
    EXPECT_NE(lua("animation3d.newBoneMap(small.skeleton, {tail = 'mini.hips'})").find("The bones of a bone map name \"tail\", which is not a bone of the humanoid profile."), std::string::npos);
    EXPECT_NE(lua("animation3d.newBoneMap(small.skeleton, {hips = 'mini.hips'})").find("The bone map lacks \"spine\", which every humanoid skeleton needs."), std::string::npos);
}

// A clip of the tall skeleton raises the arm of the small one and moves its hips half as far.
TEST_F(BoneMap3DTest, RetargetsAClipToAnotherSkeleton) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local moved = raise:retargeted(tall, small, {framesPerSecond = 10})
        local pose = animation3d.newPose(small.skeleton)
        pose:sample(moved, 1)
        pose:computeModelMatrices()
        local shoulder = pose:modelMatrix('mini.leftUpperArm'):apply({0, 0, 0})
        local hand = pose:modelMatrix('mini.leftHand'):apply({0, 0, 0})
        local hips = pose:modelMatrix('mini.hips'):apply({0, 0, 0})
        return string.format('%.3f %.3f %.3f %.3f %d', math.abs(hand.x - shoulder.x), hand.y - shoulder.y, hips.y, hips.z, moved.tracks[1].keyCount)
    )"), "0.000 0.300 0.500 1.000 11");
    // clang-format on
    EXPECT_NE(lua("raise:retargeted(tall, small, {fps = 10})").find("Unknown option \"fps\"."), std::string::npos);
    EXPECT_NE(lua("raise:retargeted(tall, small, {ignoredBones = {'wing'}})").find("The bone \"wing\" of \"ignoredBones\" is not a bone of the skeleton of the clip \"raise\"."), std::string::npos);
}

} // namespace haylen::lua::animation3d
