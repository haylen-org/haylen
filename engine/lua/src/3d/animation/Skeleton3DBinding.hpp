#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/PoseSampler3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::animation3d {

// A pose that Lua holds, with the sampler of the clip it sampled last and of the additive clip it added last, each with its cursors, so sampling a base and an additive layer frame after frame binds each clip once, and the weights of the last mask, which the next mask reuses.
struct ScriptedPose3D {
    // A clip that the pose samples, bound to its skeleton once, with the cursors of its tracks.
    struct Bound {
        std::shared_ptr<const haylen::animation3d::PoseSampler3D> sampler;
        std::vector<std::size_t> cursors;
    };

    haylen::animation3d::Pose3D pose;
    std::vector<Bound> bound;
    std::vector<float> mask;
};

} // namespace haylen::lua::animation3d

namespace haylen::lua {

template <> struct Type<haylen::animation3d::Skeleton3D> {
    static constexpr const char* kName = "haylen.Skeleton3D";
    using Storage = std::shared_ptr<haylen::animation3d::Skeleton3D>;
};

template <> struct Type<lua::animation3d::ScriptedPose3D> {
    static constexpr const char* kName = "haylen.Pose3D";
    using Storage = std::shared_ptr<lua::animation3d::ScriptedPose3D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation3d {

// Installs the `Skeleton3D` and `Pose3D` classes of `haylen.animation3d`: the bones of a character and the pose of one character, which clips write and skins read.
class Skeleton3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a skeleton with `newSkeleton(bones)`, a skeleton of a skin of a glTF document with `skeletonFromGltf(document, skin)` and a pose with `newPose(skeleton)`.
    static int create(lua_State* L);
    static int fromGltf(lua_State* L);
    static int createPose(lua_State* L);

    [[nodiscard]] static std::shared_ptr<const haylen::animation3d::Skeleton3D> checkSkeleton(lua_State* L, int index);
    [[nodiscard]] static ScriptedPose3D& checkPose(lua_State* L, int index);

    // Reads a bone of the skeleton by its name or by its place counted from one.
    [[nodiscard]] static std::size_t readBone(lua_State* L, int index, const haylen::animation3d::Skeleton3D& skeleton);
    static void push(lua_State* L, std::shared_ptr<const haylen::animation3d::Skeleton3D> skeleton);

  private:
    static constexpr std::array<std::string_view, 5> kBoneFields{"name", "parent", "position", "rotation", "scale"};
    static constexpr std::array<std::string_view, 2> kLayerFields{"weight", "mask"};

    static int boneCount(lua_State* L);
    static int bones(lua_State* L);
    static int findBone(lua_State* L);
    static int poseSkeleton(lua_State* L);
    static int setRest(lua_State* L);
    static int writeTransforms(lua_State* L);
    static int readTransforms(lua_State* L);

    // Reads the float buffer at the index and the optional position counted from one after it, and returns the floats from that position.
    [[nodiscard]] static std::span<float> readBuffer(lua_State* L, int index);
    static int sample(lua_State* L);
    static int sampleBlend(lua_State* L);
    static int sampleAdditive(lua_State* L);
    static void sampleLayer(lua_State* L, bool additive);
    [[nodiscard]] static ScriptedPose3D::Bound& bind(ScriptedPose3D& self, const std::shared_ptr<haylen::animation3d::Clip3D>& clip);
    static void readMask(lua_State* L, int index, ScriptedPose3D& self);
    static int transform(lua_State* L);
    static int setTransform(lua_State* L);
    static int computeModelMatrices(lua_State* L);
    static int modelMatrix(lua_State* L);
};

} // namespace haylen::lua::animation3d
