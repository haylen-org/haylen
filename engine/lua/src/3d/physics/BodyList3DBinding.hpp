#pragma once

#include <lua.hpp>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/lua/HandleList.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua::physics3d {

// Checks the bodies that join a `BodyList3D` of `haylen.physics3d`, the list that `world:newBodyList` makes and that `world:readTransforms` and `world:writeTransforms` read in place.
class BodyList3DBinding final {
  public:
    // Returns the body at `value`, and raises an error unless it is a live body of the world at `world`.
    [[nodiscard]] static haylen::physics3d::Body3D checkBody(lua_State* L, int world, int value);
};

using BodyList3D = lua::HandleList<haylen::physics3d::Body3D, &BodyList3DBinding::checkBody>;

} // namespace haylen::lua::physics3d

namespace haylen::lua {

template <> struct Type<physics3d::BodyList3D> {
    static constexpr const char* kName = "haylen.BodyList3D";
    using Storage = physics3d::BodyList3D;
};

} // namespace haylen::lua
