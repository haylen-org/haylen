#include "3d/animation/Animation3DBinding.hpp"

#include <lua.hpp>

#include <array>

#include "3d/animation/Animator3DBinding.hpp"
#include "3d/animation/AnimatorGroup3DBinding.hpp"
#include "3d/animation/BoneMap3DBinding.hpp"
#include "3d/animation/Clip3DBinding.hpp"
#include "3d/animation/ClipPlayer3DBinding.hpp"
#include "3d/animation/MorphTargets3DBinding.hpp"
#include "3d/animation/PoseBatch3DBinding.hpp"
#include "3d/animation/Skeleton3DBinding.hpp"
#include "3d/animation/SkeletonModifier3DBinding.hpp"
#include "3d/animation/Skin3DBinding.hpp"
#include "3d/animation/Timeline3DBinding.hpp"
#include "3d/animation/Track3DBinding.hpp"
#include "haylen/lua/Binding.hpp"

namespace haylen::lua::animation3d {

int Animation3DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newTrack", &lua::Binding::native<&Track3DBinding::create>}, {"animator", &lua::Binding::native<&Animator3DBinding::create>}, {"newAnimatorGroup", &lua::Binding::native<&AnimatorGroup3DBinding::create>}, {"newClip", &lua::Binding::native<&Clip3DBinding::create>}, {"clipFromGltf", &lua::Binding::native<&Clip3DBinding::fromGltf>}, {"clipsFromGltf", &lua::Binding::native<&Clip3DBinding::allFromGltf>}, {"clipFromMorphSequence", &lua::Binding::native<&Clip3DBinding::fromMorphSequence>}, {"newClipPlayer", &lua::Binding::native<&ClipPlayer3DBinding::create>}, {"newTimeline", &lua::Binding::native<&Timeline3DBinding::create>}, {"newTimelinePlayer", &lua::Binding::native<&Timeline3DBinding::createPlayer>}, {"newSkeleton", &lua::Binding::native<&Skeleton3DBinding::create>}, {"newBoneMap", &lua::Binding::native<&BoneMap3DBinding::create>}, {"skeletonFromGltf", &lua::Binding::native<&Skeleton3DBinding::fromGltf>}, {"newPose", &lua::Binding::native<&Skeleton3DBinding::createPose>}, {"newSkin", &lua::Binding::native<&Skin3DBinding::create>}, {"skinFromGltf", &lua::Binding::native<&Skin3DBinding::fromGltf>}, {"skinWeightsFromGltf", &lua::Binding::native<&Skin3DBinding::weightsFromGltf>}, {"newPoseBatch", &lua::Binding::native<&PoseBatch3DBinding::create>}, {"newMorphTargets", &lua::Binding::native<&MorphTargets3DBinding::create>}, {"morphTargetsFromGltf", &lua::Binding::native<&MorphTargets3DBinding::fromGltf>}, {"addModifierKind", &lua::Binding::native<&SkeletonModifier3DBinding::addKind>}, {"modifierKinds", &lua::Binding::native<&SkeletonModifier3DBinding::kinds>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    MorphTargets3DBinding::pushFaceExpressions(L);
    lua_setfield(L, -2, "faceExpressions");
    BoneMap3DBinding::pushHumanoidBones(L);
    lua_setfield(L, -2, "humanoidBones");
    return 1;
}

void Animation3DBinding::install(lua_State* L) {
    Track3DBinding::install(L);
    Animator3DBinding::install(L);
    Clip3DBinding::install(L);
    AnimatorGroup3DBinding::install(L);
    ClipPlayer3DBinding::install(L);
    Timeline3DBinding::install(L);
    Skeleton3DBinding::install(L);
    BoneMap3DBinding::install(L);
    SkeletonModifier3DBinding::install(L);
    Skin3DBinding::install(L);
    PoseBatch3DBinding::install(L);
    MorphTargets3DBinding::install(L);
    lua::Binding::preload(L, "haylen.animation3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::animation3d
