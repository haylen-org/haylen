#pragma once

#include <lua.hpp>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/lua/HandleList.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua::physics2d {

// Checks the bodies that join a `BodyList2D` of `haylen.physics2d`, the list that `world:newBodyList` makes and that `world:readTransforms` and `world:writeTransforms` read in place.
class BodyList2DBinding final {
  public:
    // Returns the body at `value`, and raises an error unless it is a live body of the world at `world`.
    [[nodiscard]] static haylen::physics2d::Body2D checkBody(lua_State* L, int world, int value);
};

using BodyList2D = lua::HandleList<haylen::physics2d::Body2D, &BodyList2DBinding::checkBody>;

} // namespace haylen::lua::physics2d

namespace haylen::lua {

template <> struct Type<physics2d::BodyList2D> {
    static constexpr const char* kName = "haylen.BodyList2D";
    using Storage = physics2d::BodyList2D;
};

} // namespace haylen::lua
