#include "3d/navigation/CrowdBinding.hpp"

#include <lua.hpp>

#include <bitset>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/navigation/NavMeshBinding.hpp"
#include "3d/navigation/NavigationOptions.hpp"
#include "3d/navigation/QueryFilterBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::navigation3d {

ScriptedCrowd3D& CrowdBinding::checkSelf(lua_State* L) {
    return lua::Userdata::check<ScriptedCrowd3D>(L, 1);
}

haylen::navigation3d::Crowd3D::AgentId CrowdBinding::checkAgent(lua_State* L, int index) {
    return lua::Stack::read<std::uint32_t>(L, index);
}

int CrowdBinding::create(lua_State* L) {
    const std::shared_ptr<haylen::navigation3d::NavMesh3D>& mesh = lua::Userdata::checkShared<haylen::navigation3d::NavMesh3D>(L, 1);
    const haylen::navigation3d::Crowd3D::Options options = NavigationOptions::readCrowd(L, 2);
    auto crowd = std::make_shared<haylen::navigation3d::Crowd3D>(*mesh, options);
    lua::Runtime::getEngine(L).getService<haylen::navigation3d::Navigation3DPlugin>().track(crowd);
    lua::Userdata::emplace<ScriptedCrowd3D>(L, ScriptedCrowd3D{.mesh = mesh, .crowd = std::move(crowd)});
    return 1;
}

haylen::navigation3d::Crowd3D::AgentOptions CrowdBinding::readAgent(lua_State* L, const lua::Options& fields, haylen::navigation3d::Crowd3D& crowd, int index, haylen::navigation3d::Crowd3D::AgentOptions options) {
    fields.read("radius", options.radius);
    fields.read("height", options.height);
    fields.read("maxSpeed", options.maxSpeed);
    fields.read("maxAcceleration", options.maxAcceleration);
    fields.read("collisionRange", options.collisionRange);
    fields.read("pathOptimizationRange", options.pathOptimizationRange);
    fields.read("separationWeight", options.separationWeight);
    fields.read("avoidance", options.avoidance);
    fields.read("anticipateTurns", options.anticipateTurns);
    fields.read("optimizeVisibility", options.optimizeVisibility);
    fields.read("optimizeTopology", options.optimizeTopology);
    fields.read("separation", options.separation);
    fields.read("linkTraversal", options.linkTraversal);
    fields.read("jumpHeight", options.jumpHeight);
    fields.read("climbSpeed", options.climbSpeed);

    lua_getfield(L, index, "filter");
    if (!lua_isnil(L, -1)) {
        options.filter = crowd.shareFilter(lua::Userdata::check<ScriptedQueryFilter3D>(L, -1).filter);
    }
    lua_pop(L, 1);
    return options;
}

// Gives every agent that walks with a filter another one with `setFilter(filter, replacement)`, where a nil filter is the one of the agents that name none, now and later.
int CrowdBinding::setFilter(lua_State* L) {
    haylen::navigation3d::Crowd3D& crowd = *checkSelf(L).crowd;
    const haylen::navigation3d::NavQueryFilter3D& replacement = lua::Userdata::check<ScriptedQueryFilter3D>(L, 3).filter;
    if (lua_isnoneornil(L, 2)) {
        crowd.setFilter(0, replacement);
        return 0;
    }

    // Two places of the crowd hold equal filters once a filter took the value of another one, so each one that agents walk by changes.
    const haylen::navigation3d::NavQueryFilter3D current = lua::Userdata::check<ScriptedQueryFilter3D>(L, 2).filter;
    std::bitset<haylen::navigation3d::Crowd3D::kMaxFilters> found;
    for (const haylen::navigation3d::Crowd3D::AgentId id : crowd.getAgents()) {
        const std::size_t index = crowd.getAgentOptions(id).filter;
        if (crowd.getFilters()[index] == current) {
            found.set(index);
        }
    }
    if (found.none()) {
        throw std::invalid_argument("No agent of the crowd walks with this filter. Name a filter that \"addAgent\" or \"setFilter\" gave the agents.");
    }

    for (std::size_t index = 0; index < found.size(); ++index) {
        if (found.test(index)) {
            crowd.setFilter(index, replacement);
        }
    }
    return 0;
}

int CrowdBinding::addAgent(lua_State* L) {
    haylen::navigation3d::Crowd3D& crowd = *checkSelf(L).crowd;
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {NavigationOptions::kAgentFields, NavigationOptions::kPositionField});
    haylen::navigation3d::Crowd3D::AgentOptions options;
    fields.read("position", options.position);
    lua_pushinteger(L, crowd.addAgent(readAgent(L, fields, crowd, 2, options)));
    return 1;
}

// Changes the options that the table of `setAgent(id, options)` names, and the agent keeps every other one.
int CrowdBinding::setAgent(lua_State* L) {
    haylen::navigation3d::Crowd3D& crowd = *checkSelf(L).crowd;
    const haylen::navigation3d::Crowd3D::AgentId id = checkAgent(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {NavigationOptions::kAgentFields});
    crowd.setAgent(id, readAgent(L, fields, crowd, 3, crowd.getAgentOptions(id)));
    return 0;
}

// Lists the options of an agent, with the filter it walks with.
int CrowdBinding::agentOptions(lua_State* L) {
    const ScriptedCrowd3D& self = checkSelf(L);
    const haylen::navigation3d::Crowd3D& crowd = *self.crowd;
    const haylen::navigation3d::Crowd3D::AgentOptions& options = crowd.getAgentOptions(checkAgent(L, 2));
    lua_createtable(L, 0, 16);
    lua::Stack::push(L, options.radius);
    lua_setfield(L, -2, "radius");
    lua::Stack::push(L, options.height);
    lua_setfield(L, -2, "height");
    lua::Stack::push(L, options.maxSpeed);
    lua_setfield(L, -2, "maxSpeed");
    lua::Stack::push(L, options.maxAcceleration);
    lua_setfield(L, -2, "maxAcceleration");
    lua::Stack::push(L, options.collisionRange);
    lua_setfield(L, -2, "collisionRange");
    lua::Stack::push(L, options.pathOptimizationRange);
    lua_setfield(L, -2, "pathOptimizationRange");
    lua::Stack::push(L, options.separationWeight);
    lua_setfield(L, -2, "separationWeight");
    lua::Stack::push(L, options.avoidance);
    lua_setfield(L, -2, "avoidance");
    lua::Stack::push(L, options.anticipateTurns);
    lua_setfield(L, -2, "anticipateTurns");
    lua::Stack::push(L, options.optimizeVisibility);
    lua_setfield(L, -2, "optimizeVisibility");
    lua::Stack::push(L, options.optimizeTopology);
    lua_setfield(L, -2, "optimizeTopology");
    lua::Stack::push(L, options.separation);
    lua_setfield(L, -2, "separation");
    lua::Stack::push(L, options.linkTraversal);
    lua_setfield(L, -2, "linkTraversal");
    lua::Stack::push(L, options.jumpHeight);
    lua_setfield(L, -2, "jumpHeight");
    lua::Stack::push(L, options.climbSpeed);
    lua_setfield(L, -2, "climbSpeed");
    lua::Userdata::emplace<ScriptedQueryFilter3D>(L, ScriptedQueryFilter3D{.filter = crowd.getFilters()[options.filter], .areas = crowd.getAreas()});
    lua_setfield(L, -2, "filter");
    return 1;
}

int CrowdBinding::removeAgent(lua_State* L) {
    lua::Stack::push(L, checkSelf(L).crowd->removeAgent(checkAgent(L, 2)));
    return 1;
}

int CrowdBinding::hasAgent(lua_State* L) {
    lua::Stack::push(L, checkSelf(L).crowd->hasAgent(checkAgent(L, 2)));
    return 1;
}

int CrowdBinding::setTarget(lua_State* L) {
    lua::Stack::push(L, checkSelf(L).crowd->setTarget(checkAgent(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3)));
    return 1;
}

// Sends every agent at once with `setTargets(buffer[, first])`, three numbers for each agent in the order of `crowd.agents`.
int CrowdBinding::setTargets(lua_State* L) {
    ScriptedCrowd3D& self = checkSelf(L);
    self.crowd->setTargets(lua::core::FloatBufferBinding::readRange(L, 2));
    return 0;
}

int CrowdBinding::setVelocity(lua_State* L) {
    checkSelf(L).crowd->setVelocity(checkAgent(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int CrowdBinding::clearTarget(lua_State* L) {
    checkSelf(L).crowd->clearTarget(checkAgent(L, 2));
    return 0;
}

int CrowdBinding::setPosition(lua_State* L) {
    lua::Stack::push(L, checkSelf(L).crowd->setPosition(checkAgent(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3)));
    return 1;
}

int CrowdBinding::completeLink(lua_State* L) {
    lua::Stack::push(L, checkSelf(L).crowd->completeLink(checkAgent(L, 2)));
    return 1;
}

// Steps every agent with `step(dt)`, spread over the job system of the engine.
int CrowdBinding::step(lua_State* L) {
    ScriptedCrowd3D& self = checkSelf(L);
    self.crowd->step(lua::Stack::read<float>(L, 2), &lua::Runtime::getEngine(L).getJobs());
    return 0;
}

int CrowdBinding::position(lua_State* L) {
    lua::Stack::push(L, checkSelf(L).crowd->getPosition(checkAgent(L, 2)));
    return 1;
}

int CrowdBinding::velocity(lua_State* L) {
    lua::Stack::push(L, checkSelf(L).crowd->getVelocity(checkAgent(L, 2)));
    return 1;
}

int CrowdBinding::state(lua_State* L) {
    lua::Stack::push(L, checkSelf(L).crowd->getState(checkAgent(L, 2)));
    return 1;
}

int CrowdBinding::partial(lua_State* L) {
    lua::Stack::push(L, checkSelf(L).crowd->isPartial(checkAgent(L, 2)));
    return 1;
}

int CrowdBinding::target(lua_State* L) {
    const std::optional<haylen::math::Vec3> found = checkSelf(L).crowd->getTarget(checkAgent(L, 2));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *found);
    return 1;
}

// Writes the positions of every agent with `readPositions(buffer[, first])`, three numbers for each agent in the order of `crowd.agents`.
int CrowdBinding::readPositions(lua_State* L) {
    checkSelf(L).crowd->readPositions(lua::core::FloatBufferBinding::readRange(L, 2));
    return 0;
}

int CrowdBinding::readVelocities(lua_State* L) {
    checkSelf(L).crowd->readVelocities(lua::core::FloatBufferBinding::readRange(L, 2));
    return 0;
}

void CrowdBinding::pushLinkEntry(lua_State* L, const haylen::navigation3d::Crowd3D::LinkEntry& entry) {
    lua_createtable(L, 0, 5);
    lua_pushinteger(L, entry.agent);
    lua_setfield(L, -2, "agent");
    lua_pushinteger(L, entry.link);
    lua_setfield(L, -2, "link");
    lua::Stack::push(L, entry.kind);
    lua_setfield(L, -2, "kind");
    lua::Stack::push(L, entry.start);
    lua_setfield(L, -2, "start");
    lua::Stack::push(L, entry.end);
    lua_setfield(L, -2, "end");
}

// Lists the agents that reached a link in the last step as `{agent, link, kind, start, end}`.
int CrowdBinding::linkEntries(lua_State* L) {
    const std::vector<haylen::navigation3d::Crowd3D::LinkEntry>& entries = checkSelf(L).crowd->getLinkEntries();
    lua_createtable(L, static_cast<int>(entries.size()), 0);
    for (std::size_t index = 0; index < entries.size(); ++index) {
        pushLinkEntry(L, entries[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int CrowdBinding::agents(lua_State* L) {
    const std::vector<haylen::navigation3d::Crowd3D::AgentId>& ids = checkSelf(L).crowd->getAgents();
    lua_createtable(L, static_cast<int>(ids.size()), 0);
    for (std::size_t index = 0; index < ids.size(); ++index) {
        lua_pushinteger(L, ids[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int CrowdBinding::count(lua_State* L) {
    lua::Stack::push(L, checkSelf(L).crowd->getAgentCount());
    return 1;
}

int CrowdBinding::equal(lua_State* L) {
    const auto* first = lua::Userdata::test<ScriptedCrowd3D>(L, 1);
    const auto* second = lua::Userdata::test<ScriptedCrowd3D>(L, 2);
    lua::Stack::push(L, first != nullptr && second != nullptr && first->crowd == second->crowd);
    return 1;
}

lua::RegisteredObjects::Object CrowdBinding::findObject(lua_State* L, int index) {
    return {.type = &lua::Runtime::getEngine(L).getTypes().get<haylen::navigation3d::Crowd3D>(), .pointer = lua::Userdata::check<ScriptedCrowd3D>(L, index).crowd};
}

HaylenInstance CrowdBinding::readObject(lua_State* L, int index) {
    return {.type = lua::Runtime::getEngine(L).getTypes().get<haylen::navigation3d::Crowd3D>().getId(), .pointer = lua::Userdata::check<ScriptedCrowd3D>(L, index).crowd.get()};
}

void CrowdBinding::pushObject(lua_State* L, const void* object) {
    auto& crowd = *static_cast<haylen::navigation3d::Crowd3D*>(const_cast<void*>(object));
    lua::Userdata::emplace<ScriptedCrowd3D>(L, ScriptedCrowd3D{.mesh = nullptr, .crowd = crowd.shared_from_this()});
}

void CrowdBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedCrowd3D>(L).function("addAgent", &lua::Binding::native<&addAgent>).function("setAgent", &lua::Binding::native<&setAgent>).function("agentOptions", &lua::Binding::native<&agentOptions>).function("setFilter", &lua::Binding::native<&setFilter>).function("removeAgent", &lua::Binding::native<&removeAgent>).function("hasAgent", &lua::Binding::native<&hasAgent>).function("setTarget", &lua::Binding::native<&setTarget>).function("setTargets", &lua::Binding::native<&setTargets>).function("setVelocity", &lua::Binding::native<&setVelocity>).function("clearTarget", &lua::Binding::native<&clearTarget>).function("setPosition", &lua::Binding::native<&setPosition>).function("completeLink", &lua::Binding::native<&completeLink>).function("step", &lua::Binding::native<&step>).function("position", &lua::Binding::native<&position>).function("velocity", &lua::Binding::native<&velocity>).function("state", &lua::Binding::native<&state>).function("partial", &lua::Binding::native<&partial>).function("target", &lua::Binding::native<&target>).function("readPositions", &lua::Binding::native<&readPositions>).function("readVelocities", &lua::Binding::native<&readVelocities>).function("linkEntries", &lua::Binding::native<&linkEntries>).property("agents", &lua::Binding::native<&agents>).property("count", &lua::Binding::native<&count>).meta("__eq", &lua::Binding::native<&equal>).install();
    lua::RegisteredObjects::add<ScriptedCrowd3D, haylen::navigation3d::Crowd3D>(L, kAccess);
}

} // namespace haylen::lua::navigation3d
