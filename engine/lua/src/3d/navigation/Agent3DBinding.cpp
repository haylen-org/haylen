#include "3d/navigation/Agent3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "3d/navigation/Crowd3DBinding.hpp"
#include "3d/navigation/NavMesh3DBinding.hpp"
#include "3d/navigation/NavQueryFilter3DBinding.hpp"
#include "3d/navigation/NavigationOptions3D.hpp"
#include "3d/navigation/ScriptedCrowd3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/DVec3.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "nodes/WorldBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::navigation3d {

using haylen::navigation3d::Agent3D;
using haylen::navigation3d::Crowd3D;
using haylen::navigation3d::Navigation3DPlugin;
using haylen::navigation3d::NavMesh3D;

int Agent3DBinding::create(lua_State* L) {
    lua::Userdata::emplace<Agent3D>(L, lua::Userdata::check<haylen::nodes::Component>(L, 1));
    return 1;
}

void Agent3DBinding::pushCrowd(lua_State* L, const std::shared_ptr<NavMesh3D>& mesh, const std::shared_ptr<Crowd3D>& crowd) {
    if (!crowd) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::emplace<ScriptedCrowd3D>(L, ScriptedCrowd3D{.mesh = mesh, .crowd = crowd});
}

int Agent3DBinding::setMesh(lua_State* L) {
    haylen::nodes::World& world = lua::nodes::WorldBinding::check(L, 1);
    const std::shared_ptr<NavMesh3D> mesh = lua_isnoneornil(L, 2) ? nullptr : lua::Userdata::checkShared<NavMesh3D>(L, 2);
    const Crowd3D::Options options = NavigationOptions3D::readCrowd(L, 3, NavigationOptions3D::kPlaceFields);
    std::string name;
    std::optional<haylen::math::DVec3> origin;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {NavigationOptions3D::kCrowdFields, NavigationOptions3D::kPlaceFields})) {
        fields->read("name", name);
        fields->read("origin", origin);
    }

    pushCrowd(L, mesh, lua::Runtime::getEngine(L).getService<Navigation3DPlugin>().setMesh(world, mesh, name, options, origin));
    return 1;
}

int Agent3DBinding::findMesh(lua_State* L) {
    const haylen::nodes::World& world = lua::nodes::WorldBinding::check(L, 1);
    const std::string name = lua_isnoneornil(L, 2) ? std::string() : lua::Stack::read<std::string>(L, 2);
    const std::shared_ptr<NavMesh3D> mesh = lua::Runtime::getEngine(L).getService<Navigation3DPlugin>().findMesh(world, name);
    if (!mesh) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<NavMesh3D>(L, mesh);
    return 1;
}

int Agent3DBinding::findCrowd(lua_State* L) {
    const haylen::nodes::World& world = lua::nodes::WorldBinding::check(L, 1);
    const std::string name = lua_isnoneornil(L, 2) ? std::string() : lua::Stack::read<std::string>(L, 2);
    const Navigation3DPlugin& plugin = lua::Runtime::getEngine(L).getService<Navigation3DPlugin>();
    pushCrowd(L, plugin.findMesh(world, name), plugin.findCrowd(world, name));
    return 1;
}

int Agent3DBinding::findMeshOrigin(lua_State* L) {
    const haylen::nodes::World& world = lua::nodes::WorldBinding::check(L, 1);
    const std::string name = lua_isnoneornil(L, 2) ? std::string() : lua::Stack::read<std::string>(L, 2);
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<Navigation3DPlugin>().findMeshOrigin(world, name));
    return 1;
}

int Agent3DBinding::getComponent(lua_State* L) {
    lua::nodes::ComponentBinding::push(L, lua::Userdata::check<Agent3D>(L, 1).getComponent());
    return 1;
}

int Agent3DBinding::walkTo(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Agent3D>(L, 1).walkTo(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int Agent3DBinding::steer(lua_State* L) {
    lua::Userdata::check<Agent3D>(L, 1).steer(lua::Stack::read<haylen::math::Vec3>(L, 2));
    return 0;
}

int Agent3DBinding::stop(lua_State* L) {
    lua::Userdata::check<Agent3D>(L, 1).stop();
    return 0;
}

int Agent3DBinding::completeLink(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Agent3D>(L, 1).completeLink());
    return 1;
}

int Agent3DBinding::getTarget(lua_State* L) {
    const std::optional<haylen::math::Vec3> target = lua::Userdata::check<Agent3D>(L, 1).getTarget();
    if (!target) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *target);
    return 1;
}

int Agent3DBinding::getVelocity(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Agent3D>(L, 1).getVelocity());
    return 1;
}

int Agent3DBinding::getState(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Agent3D>(L, 1).getState());
    return 1;
}

int Agent3DBinding::isPartial(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Agent3D>(L, 1).isPartial());
    return 1;
}

// The filter names the areas of the mesh that the agent walks.
int Agent3DBinding::getFilter(lua_State* L) {
    const Agent3D& agent = lua::Userdata::check<Agent3D>(L, 1);
    const std::shared_ptr<NavMesh3D> mesh = agent.getMesh();
    lua::Userdata::emplace<ScriptedNavQueryFilter3D>(L, ScriptedNavQueryFilter3D{.filter = agent.getFilter(), .areas = mesh ? mesh->getAreas() : std::vector<std::string>{}});
    return 1;
}

int Agent3DBinding::setFilter(lua_State* L) {
    lua::Userdata::check<Agent3D>(L, 1).setFilter(lua::Userdata::check<ScriptedNavQueryFilter3D>(L, 3).filter);
    return 0;
}

int Agent3DBinding::getMesh(lua_State* L) {
    const std::shared_ptr<NavMesh3D> mesh = lua::Userdata::check<Agent3D>(L, 1).getMesh();
    if (!mesh) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<NavMesh3D>(L, mesh);
    return 1;
}

int Agent3DBinding::getCrowd(lua_State* L) {
    const Agent3D& agent = lua::Userdata::check<Agent3D>(L, 1);
    pushCrowd(L, agent.getMesh(), agent.getCrowd());
    return 1;
}

int Agent3DBinding::getId(lua_State* L) {
    const std::optional<Crowd3D::AgentId> id = lua::Userdata::check<Agent3D>(L, 1).getId();
    if (!id) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushinteger(L, *id);
    return 1;
}

int Agent3DBinding::on(lua_State* L) {
    const Agent3D& agent = lua::Userdata::check<Agent3D>(L, 1);
    const auto name = lua::Stack::read<std::string>(L, 2);
    const std::optional<Agent3D::Event> event = haylen::core::EnumNames<Agent3D::Event>::fromName(name);
    if (!event) {
        throw std::invalid_argument("An agent has no event \"" + name + "\". Listen to \"arrive\" or \"link\".");
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    if (event == Agent3D::Event::Link) {
        auto slot = [main, function = listener.function](const Crowd3D::LinkEntry& entry) {
            lua::Runtime::runReporting(main, [main, &function, &entry] {
                lua::Runtime::protectedRun(main, [&function, &entry](lua_State* state) {
                    if (function->push(state)) {
                        Crowd3DBinding::pushLinkEntry(state, entry);
                        lua_call(state, 1, 0);
                    }
                });
            });
        };
        lua::Owners::pushConnection(L, listener, agent.onLink(std::move(slot), {.owner = listener.lifetime}));
        return 1;
    }

    auto slot = [main, function = listener.function](const Agent3D::Arrival& arrival) {
        lua::Runtime::runReporting(main, [main, &function, &arrival] {
            lua::Runtime::protectedRun(main, [&function, &arrival](lua_State* state) {
                if (function->push(state)) {
                    lua_createtable(state, 0, 2);
                    lua::Stack::push(state, arrival.position);
                    lua_setfield(state, -2, "position");
                    lua::Stack::push(state, arrival.partial);
                    lua_setfield(state, -2, "partial");
                    lua_call(state, 1, 0);
                }
            });
        });
    };
    // clang-format on
    lua::Owners::pushConnection(L, listener, agent.onArrive(std::move(slot), {.owner = listener.lifetime}));
    return 1;
}

void Agent3DBinding::install(lua_State* L) {
    lua::nodes::ComponentEvents::add(L, "agent3d", &lua::Binding::native<&create>);
    // clang-format off
    lua::ClassBuilder<Agent3D>(L)
        .property("component", &lua::Binding::native<&getComponent>)
        .property("target", &lua::Binding::native<&getTarget>)
        .property("velocity", &lua::Binding::native<&getVelocity>)
        .property("state", &lua::Binding::native<&getState>)
        .property("partial", &lua::Binding::native<&isPartial>)
        .property("filter", &lua::Binding::native<&getFilter>, &lua::Binding::native<&setFilter>)
        .property("mesh", &lua::Binding::native<&getMesh>)
        .property("crowd", &lua::Binding::native<&getCrowd>)
        .property("id", &lua::Binding::native<&getId>)
        .function("walkTo", &lua::Binding::native<&walkTo>)
        .function("steer", &lua::Binding::native<&steer>)
        .function("stop", &lua::Binding::native<&stop>)
        .function("completeLink", &lua::Binding::native<&completeLink>)
        .function("on", &lua::Binding::native<&on>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::navigation3d
