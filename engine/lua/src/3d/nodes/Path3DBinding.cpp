#include "3d/nodes/Path3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/nodes/Component.hpp"
#include "math/Curve3DBinding.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::nodes3d {

using haylen::math::Spline3D;
using haylen::nodes3d::Path3D;
using haylen::nodes3d::PathFollower3D;

int Path3DBinding::createPath(lua_State* L) {
    lua::Userdata::emplace<Path3D>(L, lua::Userdata::check<haylen::nodes::Component>(L, 1));
    return 1;
}

int Path3DBinding::createFollower(lua_State* L) {
    lua::Userdata::emplace<PathFollower3D>(L, lua::Userdata::check<haylen::nodes::Component>(L, 1));
    return 1;
}

int Path3DBinding::getPathComponent(lua_State* L) {
    lua::nodes::ComponentBinding::push(L, lua::Userdata::check<Path3D>(L, 1).getComponent());
    return 1;
}

int Path3DBinding::getSpline(lua_State* L) {
    const std::shared_ptr<const Spline3D> spline = lua::Userdata::check<Path3D>(L, 1).getSpline();
    if (!spline) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<Spline3D>(L, *spline);
    return 1;
}

int Path3DBinding::setSpline(lua_State* L) {
    lua::Userdata::check<Path3D>(L, 1).setSpline(lua::Userdata::check<Spline3D>(L, 3));
    return 0;
}

int Path3DBinding::getPlace(lua_State* L) {
    const Path3D::Place place = lua::Userdata::check<Path3D>(L, 1).getPlace(lua::Stack::read<float>(L, 2));
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, place.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, place.rotation);
    lua_setfield(L, -2, "rotation");
    return 1;
}

int Path3DBinding::getFollowerComponent(lua_State* L) {
    lua::nodes::ComponentBinding::push(L, lua::Userdata::check<PathFollower3D>(L, 1).getComponent());
    return 1;
}

int Path3DBinding::getFollowerPath(lua_State* L) {
    std::optional<Path3D> path = lua::Userdata::check<PathFollower3D>(L, 1).getPath();
    if (!path) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<Path3D>(L, std::move(*path));
    return 1;
}

int Path3DBinding::on(lua_State* L) {
    const PathFollower3D& follower = lua::Userdata::check<PathFollower3D>(L, 1);
    const auto name = lua::Stack::read<std::string>(L, 2);
    const std::optional<PathFollower3D::Event> event = haylen::core::EnumNames<PathFollower3D::Event>::fromName(name);
    if (!event) {
        throw std::invalid_argument("A path follower has no event \"" + name + "\". Listen to \"complete\" or \"loop\".");
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto slot = [main, function = listener.function](const PathFollower3D::Passage& passage) {
        lua::Runtime::runReporting(main, [main, &function, &passage] {
            lua::Runtime::protectedRun(main, [&function, &passage](lua_State* state) {
                if (function->push(state)) {
                    lua_createtable(state, 0, 2);
                    lua::Stack::push(state, passage.distance);
                    lua_setfield(state, -2, "distance");
                    lua::Stack::push(state, passage.passes);
                    lua_setfield(state, -2, "passes");
                    lua_call(state, 1, 0);
                }
            });
        });
    };
    // clang-format on
    const haylen::core::Signal<const PathFollower3D::Passage&>::Options options{.owner = listener.lifetime};
    lua::Owners::pushConnection(L, listener, event == PathFollower3D::Event::Complete ? follower.onComplete(std::move(slot), options) : follower.onLoop(std::move(slot), options));
    return 1;
}

void Path3DBinding::install(lua_State* L) {
    lua::nodes::ComponentEvents::add(L, "pathFollower3d", &lua::Binding::native<&createFollower>);
    // clang-format off
    lua::ClassBuilder<Path3D>(L)
        .property("component", &lua::Binding::native<&getPathComponent>)
        .property("spline", &lua::Binding::native<&getSpline>, &lua::Binding::native<&setSpline>)
        .property("length", &lua::Binding::method<&Path3D::getLength>)
        .function("place", &lua::Binding::native<&getPlace>)
        .function("closestDistance", &lua::Binding::method<&Path3D::getClosestDistance>)
        .install();
    lua::ClassBuilder<PathFollower3D>(L)
        .property("component", &lua::Binding::native<&getFollowerComponent>)
        .property("path", &lua::Binding::native<&getFollowerPath>)
        .function("on", &lua::Binding::native<&on>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::nodes3d
