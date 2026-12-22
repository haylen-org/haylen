#pragma once

#include <memory>

#include "haylen/3d/animation/BoneMap3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation3d::BoneMap3D> {
    static constexpr const char* kName = "haylen.BoneMap3D";
    using Storage = std::shared_ptr<haylen::animation3d::BoneMap3D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation3d {

// Installs the `BoneMap3D` class of `haylen.animation3d`: the bones of a skeleton that play the bones of the humanoid profile, which `clip:retargeted` reads.
class BoneMap3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a bone map with `newBoneMap(skeleton[, bones])`, where `bones` names the bone of the skeleton of each bone of the profile, and every bone of the profile takes the bone named after it without `bones`.
    static int create(lua_State* L);

    [[nodiscard]] static const haylen::animation3d::BoneMap3D& check(lua_State* L, int index);

    // Pushes the bones of the humanoid profile in order, each a table with its `name`, the name of its `parent`, nil for the hips, and whether it is `required`.
    static void pushHumanoidBones(lua_State* L);

  private:
    static int skeleton(lua_State* L);
    static int bones(lua_State* L);
};

} // namespace haylen::lua::animation3d
