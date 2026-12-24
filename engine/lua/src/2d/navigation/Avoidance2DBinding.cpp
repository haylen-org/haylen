#include "2d/navigation/Avoidance2DBinding.hpp"

#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

template <> struct Type<haylen::navigation2d::Avoidance2D> {
    static constexpr const char* kName = "haylen.Avoidance2D";
    using Storage = haylen::navigation2d::Avoidance2D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation2d {

haylen::navigation2d::Avoidance2D& Avoidance2DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::navigation2d::Avoidance2D>(L, 1);
}

haylen::navigation2d::Avoidance2D::AgentId Avoidance2DBinding::readAgentId(lua_State* L) {
    return lua::Stack::read<haylen::navigation2d::Avoidance2D::AgentId>(L, 2);
}

int Avoidance2DBinding::create(lua_State* L) {
    haylen::navigation2d::Avoidance2D::Flocking flocking;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kFlockingFields});
        fields.read("separation", flocking.separation);
        fields.read("alignment", flocking.alignment);
        fields.read("cohesion", flocking.cohesion);
    }

    lua::Userdata::emplace<haylen::navigation2d::Avoidance2D>(L, flocking);
    return 1;
}

// Adds an agent with `addAgent({position, velocity, radius, maxSpeed, neighborDistance, maxNeighbors, timeHorizon, obstacleTimeHorizon})` and returns its id.
int Avoidance2DBinding::addAgent(lua_State* L) {
    haylen::navigation2d::Avoidance2D& avoidance = check(L);
    haylen::navigation2d::Avoidance2D::AgentOptions options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kAgentFields});
        fields.read("position", options.position);
        fields.read("velocity", options.velocity);
        fields.read("radius", options.radius);
        fields.read("maxSpeed", options.maxSpeed);
        fields.read("neighborDistance", options.neighborDistance);
        fields.read("maxNeighbors", options.maxNeighbors);
        fields.read("timeHorizon", options.timeHorizon);
        fields.read("obstacleTimeHorizon", options.obstacleTimeHorizon);
    }

    lua::Stack::push(L, avoidance.addAgent(options));
    return 1;
}

int Avoidance2DBinding::removeAgent(lua_State* L) {
    lua::Stack::push(L, check(L).removeAgent(readAgentId(L)));
    return 1;
}

int Avoidance2DBinding::hasAgent(lua_State* L) {
    lua::Stack::push(L, check(L).hasAgent(readAgentId(L)));
    return 1;
}

int Avoidance2DBinding::addObstacle(lua_State* L) {
    check(L).addObstacle(lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 2));
    return 0;
}

int Avoidance2DBinding::clearObstacles(lua_State* L) {
    check(L).clearObstacles();
    return 0;
}

int Avoidance2DBinding::position(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition(readAgentId(L)));
    return 1;
}

int Avoidance2DBinding::setPosition(lua_State* L) {
    check(L).setPosition(readAgentId(L), lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Avoidance2DBinding::velocity(lua_State* L) {
    lua::Stack::push(L, check(L).getVelocity(readAgentId(L)));
    return 1;
}

int Avoidance2DBinding::radius(lua_State* L) {
    lua::Stack::push(L, check(L).getRadius(readAgentId(L)));
    return 1;
}

int Avoidance2DBinding::maxSpeed(lua_State* L) {
    lua::Stack::push(L, check(L).getMaxSpeed(readAgentId(L)));
    return 1;
}

int Avoidance2DBinding::setPreferredVelocity(lua_State* L) {
    check(L).setPreferredVelocity(readAgentId(L), lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Avoidance2DBinding::preferredVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getPreferredVelocity(readAgentId(L)));
    return 1;
}

int Avoidance2DBinding::setTarget(lua_State* L) {
    check(L).setTarget(readAgentId(L), lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Avoidance2DBinding::clearTarget(lua_State* L) {
    check(L).clearTarget(readAgentId(L));
    return 0;
}

int Avoidance2DBinding::target(lua_State* L) {
    lua::Stack::push(L, check(L).getTarget(readAgentId(L)));
    return 1;
}

// Moves every agent with `step(dt)`, spreading the work over the engine job system.
int Avoidance2DBinding::step(lua_State* L) {
    check(L).step(lua::Stack::read<float>(L, 2), &lua::Runtime::getEngine(L).getJobs());
    return 0;
}

int Avoidance2DBinding::agentCount(lua_State* L) {
    lua::Stack::push(L, check(L).getAgentCount());
    return 1;
}

template <float haylen::navigation2d::Avoidance2D::Flocking::* Field> int Avoidance2DBinding::getFlocking(lua_State* L) {
    lua::Stack::push(L, check(L).getFlocking().*Field);
    return 1;
}

template <float haylen::navigation2d::Avoidance2D::Flocking::* Field> int Avoidance2DBinding::setFlocking(lua_State* L) {
    haylen::navigation2d::Avoidance2D& avoidance = check(L);
    haylen::navigation2d::Avoidance2D::Flocking flocking = avoidance.getFlocking();
    flocking.*Field = lua::Stack::read<float>(L, 3);
    avoidance.setFlocking(flocking);
    return 0;
}

void Avoidance2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::navigation2d::Avoidance2D>(L).function("addAgent", &lua::Binding::native<&addAgent>).function("removeAgent", &lua::Binding::native<&removeAgent>).function("hasAgent", &lua::Binding::native<&hasAgent>).function("addObstacle", &lua::Binding::native<&addObstacle>).function("clearObstacles", &lua::Binding::native<&clearObstacles>).function("position", &lua::Binding::native<&position>).function("setPosition", &lua::Binding::native<&setPosition>).function("velocity", &lua::Binding::native<&velocity>).function("radius", &lua::Binding::native<&radius>).function("maxSpeed", &lua::Binding::native<&maxSpeed>).function("setPreferredVelocity", &lua::Binding::native<&setPreferredVelocity>).function("preferredVelocity", &lua::Binding::native<&preferredVelocity>).function("setTarget", &lua::Binding::native<&setTarget>).function("clearTarget", &lua::Binding::native<&clearTarget>).function("target", &lua::Binding::native<&target>).function("step", &lua::Binding::native<&step>).property("agentCount", &lua::Binding::native<&agentCount>).property("separation", &lua::Binding::native<&getFlocking<&haylen::navigation2d::Avoidance2D::Flocking::separation>>, &lua::Binding::native<&setFlocking<&haylen::navigation2d::Avoidance2D::Flocking::separation>>).property("alignment", &lua::Binding::native<&getFlocking<&haylen::navigation2d::Avoidance2D::Flocking::alignment>>, &lua::Binding::native<&setFlocking<&haylen::navigation2d::Avoidance2D::Flocking::alignment>>).property("cohesion", &lua::Binding::native<&getFlocking<&haylen::navigation2d::Avoidance2D::Flocking::cohesion>>, &lua::Binding::native<&setFlocking<&haylen::navigation2d::Avoidance2D::Flocking::cohesion>>).install();
}

} // namespace haylen::lua::navigation2d
