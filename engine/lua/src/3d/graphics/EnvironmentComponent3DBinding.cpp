#include "3d/graphics/EnvironmentComponent3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <utility>

#include "3d/lighting/Environment3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

// Gives an environment component its environment with `setEnvironment(component, environment)`, or takes it away with `nil`.
int EnvironmentComponent3DBinding::setEnvironment(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    std::optional<haylen::lighting3d::Environment3D> environment;
    if (!lua_isnil(L, 2)) {
        environment = lua::Userdata::check<haylen::lighting3d::Environment3D>(L, 2);
    }

    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setEnvironment(component, std::move(environment));
    return 0;
}

// Reads the environment of an environment component with `environment(component)`, which is `nil` for a component without one.
int EnvironmentComponent3DBinding::getEnvironment(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::optional<haylen::lighting3d::Environment3D> environment = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getEnvironment(component);
    if (!environment) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *environment);
    return 1;
}

} // namespace haylen::lua::graphics3d
