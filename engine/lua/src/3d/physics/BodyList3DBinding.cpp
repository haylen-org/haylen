#include "3d/physics/BodyList3DBinding.hpp"

#include <stdexcept>

#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/ScriptedBody3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics3d {

haylen::physics3d::Body3D BodyList3DBinding::checkBody(lua_State* L, int world, int value) {
    const haylen::physics3d::Body3D body = Body3DBinding::check(L, value);
    if (lua::Userdata::check<ScriptedBody3D>(L, value).world != lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, world)) {
        throw std::runtime_error("This 3D body belongs to another 3D physics world.");
    }

    return body;
}

} // namespace haylen::lua::physics3d
