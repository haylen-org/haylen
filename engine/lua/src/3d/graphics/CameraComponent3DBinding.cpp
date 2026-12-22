#include "3d/graphics/CameraComponent3DBinding.hpp"

#include <lua.hpp>

#include "3d/graphics/Camera3DBinding.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

// Reads the camera of a camera component at the world position and rotation of its node with `camera(component)`, or writes it into the camera `into` and returns that camera, so a view that follows the node every frame makes no new camera.
int CameraComponent3DBinding::getCamera(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const haylen::graphics3d::Camera3D camera = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getCamera(component);
    if (lua_isnoneornil(L, 2)) {
        lua::Userdata::emplace<haylen::graphics3d::Camera3D>(L, camera);
        return 1;
    }

    lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2) = camera;
    lua_settop(L, 2);
    return 1;
}

// Gives a camera component the camera it draws with through `setCamera(component, camera)`, whose position and rotation the node gives.
int CameraComponent3DBinding::setCamera(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setCamera(component, camera);
    return 0;
}

} // namespace haylen::lua::graphics3d
