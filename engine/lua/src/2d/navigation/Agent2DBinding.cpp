#include "2d/navigation/Agent2DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "2d/navigation/Crowd2DBinding.hpp"
#include "2d/navigation/NavMesh2DBinding.hpp"
#include "2d/navigation/NavQueryFilter2DBinding.hpp"
#include "2d/navigation/NavigationOptions2D.hpp"
#include "2d/navigation/ScriptedCrowd2D.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "nodes/WorldBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::navigation2d {

using haylen::navigation2d::Agent2D;
using haylen::navigation2d::Crowd2D;
using haylen::navigation2d::Navigation2DPlugin;
using haylen::navigation2d::NavMesh2D;

int Agent2DBinding::create(lua_State* L) {
    lua::Userdata::emplace<Agent2D>(L, lua::Userdata::check<haylen::nodes::Component>(L, 1));
    return 1;
}

void Agent2DBinding::pushCrowd(lua_State* L, const std::shared_ptr<NavMesh2D>& mesh, const std::shared_ptr<Crowd2D>& crowd) {
    if (!crowd) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::emplace<ScriptedCrowd2D>(L, ScriptedCrowd2D{.mesh = mesh, .crowd = crowd});
}

int Agent2DBinding::setMesh(lua_State* L) {
    haylen::nodes::World& world = lua::nodes::WorldBinding::check(L, 1);
    const std::shared_ptr<NavMesh2D> mesh = lua_isnoneornil(L, 2) ? nullptr : lua::Userdata::checkShared<NavMesh2D>(L, 2);
    const Crowd2D::Options options = NavigationOptions2D::readCrowd(L, 3, NavigationOptions2D::kNameField);
    std::string name;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {NavigationOptions2D::kCrowdFields, NavigationOptions2D::kNameField})) {
        fields->read("name", name);
    }

    pushCrowd(L, mesh, lua::Runtime::getEngine(L).getService<Navigation2DPlugin>().setMesh(world, mesh, name, options));
    return 1;
}

int Agent2DBinding::findMesh(lua_State* L) {
    const haylen::nodes::World& world = lua::nodes::WorldBinding::check(L, 1);
    const std::string name = lua_isnoneornil(L, 2) ? std::string() : lua::Stack::read<std::string>(L, 2);
    const std::shared_ptr<NavMesh2D> mesh = lua::Runtime::getEngine(L).getService<Navigation2DPlugin>().findMesh(world, name);
    if (!mesh) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<NavMesh2D>(L, mesh);
    return 1;
}

int Agent2DBinding::findCrowd(lua_State* L) {
    const haylen::nodes::World& world = lua::nodes::WorldBinding::check(L, 1);
    const std::string name = lua_isnoneornil(L, 2) ? std::string() : lua::Stack::read<std::string>(L, 2);
    const Navigation2DPlugin& plugin = lua::Runtime::getEngine(L).getService<Navigation2DPlugin>();
    pushCrowd(L, plugin.findMesh(world, name), plugin.findCrowd(world, name));
    return 1;
}

int Agent2DBinding::getComponent(lua_State* L) {
    lua::nodes::ComponentBinding::push(L, lua::Userdata::check<Agent2D>(L, 1).getComponent());
    return 1;
}

int Agent2DBinding::walkTo(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Agent2D>(L, 1).walkTo(lua::Stack::read<haylen::math::Vec2>(L, 2)));
    return 1;
}

int Agent2DBinding::steer(lua_State* L) {
    lua::Userdata::check<Agent2D>(L, 1).steer(lua::Stack::read<haylen::math::Vec2>(L, 2));
    return 0;
}

int Agent2DBinding::stop(lua_State* L) {
    lua::Userdata::check<Agent2D>(L, 1).stop();
    return 0;
}

int Agent2DBinding::completeLink(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Agent2D>(L, 1).completeLink());
    return 1;
}

int Agent2DBinding::getTarget(lua_State* L) {
    const std::optional<haylen::math::Vec2> target = lua::Userdata::check<Agent2D>(L, 1).getTarget();
    if (!target) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *target);
    return 1;
}

int Agent2DBinding::getVelocity(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Agent2D>(L, 1).getVelocity());
    return 1;
}

int Agent2DBinding::getState(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Agent2D>(L, 1).getState());
    return 1;
}

int Agent2DBinding::isPartial(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Agent2D>(L, 1).isPartial());
    return 1;
}

// The filter names the areas of the mesh that the agent walks.
int Agent2DBinding::getFilter(lua_State* L) {
    const Agent2D& agent = lua::Userdata::check<Agent2D>(L, 1);
    const std::shared_ptr<NavMesh2D> mesh = agent.getMesh();
    lua::Userdata::emplace<ScriptedNavQueryFilter2D>(L, ScriptedNavQueryFilter2D{.filter = agent.getFilter(), .areas = mesh ? mesh->getAreas() : std::vector<std::string>{}});
    return 1;
}

int Agent2DBinding::setFilter(lua_State* L) {
    lua::Userdata::check<Agent2D>(L, 1).setFilter(lua::Userdata::check<ScriptedNavQueryFilter2D>(L, 3).filter);
    return 0;
}

int Agent2DBinding::getMesh(lua_State* L) {
    const std::shared_ptr<NavMesh2D> mesh = lua::Userdata::check<Agent2D>(L, 1).getMesh();
    if (!mesh) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<NavMesh2D>(L, mesh);
    return 1;
}

int Agent2DBinding::getCrowd(lua_State* L) {
    const Agent2D& agent = lua::Userdata::check<Agent2D>(L, 1);
    pushCrowd(L, agent.getMesh(), agent.getCrowd());
    return 1;
}

int Agent2DBinding::getId(lua_State* L) {
    const std::optional<Crowd2D::AgentId> id = lua::Userdata::check<Agent2D>(L, 1).getId();
    if (!id) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushinteger(L, *id);
    return 1;
}

int Agent2DBinding::on(lua_State* L) {
    const Agent2D& agent = lua::Userdata::check<Agent2D>(L, 1);
    const auto name = lua::Stack::read<std::string>(L, 2);
    const std::optional<Agent2D::Event> event = haylen::core::EnumNames<Agent2D::Event>::fromName(name);
    if (!event) {
        throw std::invalid_argument("An agent has no event \"" + name + "\". Listen to \"arrive\" or \"link\".");
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    if (event == Agent2D::Event::Link) {
        auto slot = [main, function = listener.function](const Crowd2D::LinkEntry& entry) {
            lua::Runtime::runReporting(main, [main, &function, &entry] {
                lua::Runtime::protectedRun(main, [&function, &entry](lua_State* state) {
                    if (function->push(state)) {
                        Crowd2DBinding::pushLinkEntry(state, entry);
                        lua_call(state, 1, 0);
                    }
                });
            });
        };
        lua::Owners::pushConnection(L, listener, agent.onLink(std::move(slot), {.owner = listener.lifetime}));
        return 1;
    }

    auto slot = [main, function = listener.function](const Agent2D::Arrival& arrival) {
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

void Agent2DBinding::install(lua_State* L) {
    lua::nodes::ComponentEvents::add(L, "agent2d", &lua::Binding::native<&create>);
    // clang-format off
    lua::ClassBuilder<Agent2D>(L)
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

} // namespace haylen::lua::navigation2d
