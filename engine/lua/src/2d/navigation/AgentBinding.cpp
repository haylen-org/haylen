#include "2d/navigation/AgentBinding.hpp"

#include <cstdint>
#include <vector>

#include "2d/navigation/ScriptedAgent2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Circle2D.hpp"

namespace haylen::lua {

template <> struct Type<lua::navigation2d::ScriptedAgent2D> {
    static constexpr const char* kName = "haylen.SteeringAgent2D";
    using Storage = lua::navigation2d::ScriptedAgent2D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation2d {

haylen::navigation2d::SteeringAgent2D& AgentBinding::check(lua_State* L) {
    return lua::Userdata::check<ScriptedAgent2D>(L, 1).agent;
}

int AgentBinding::create(lua_State* L) {
    haylen::navigation2d::SteeringAgent2D agent;
    haylen::navigation2d::Wanderer2D::Settings wander;
    lua_Integer seed = 1;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kAgentFields});
        fields.read("position", agent.position);
        fields.read("velocity", agent.velocity);
        fields.read("maxSpeed", agent.maxSpeed);
        fields.read("maxForce", agent.maxForce);
        fields.read("wanderDistance", wander.distance);
        fields.read("wanderRadius", wander.radius);
        fields.read("wanderJitter", wander.jitter);
        fields.read("seed", seed);
    }

    lua::Userdata::emplace<ScriptedAgent2D>(L, ScriptedAgent2D{.agent = agent, .wanderer = haylen::navigation2d::Wanderer2D(static_cast<std::uint64_t>(seed), wander)});
    return 1;
}

int AgentBinding::seek(lua_State* L) {
    lua::Stack::push(L, check(L).seek(lua::Stack::read<haylen::math::Vec2>(L, 2)));
    return 1;
}

int AgentBinding::flee(lua_State* L) {
    lua::Stack::push(L, check(L).flee(lua::Stack::read<haylen::math::Vec2>(L, 2)));
    return 1;
}

int AgentBinding::arrive(lua_State* L) {
    lua::Stack::push(L, check(L).arrive(lua::Stack::read<haylen::math::Vec2>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

int AgentBinding::separation(lua_State* L) {
    lua::Stack::push(L, check(L).separation(lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

int AgentBinding::alignment(lua_State* L) {
    lua::Stack::push(L, check(L).alignment(lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 2)));
    return 1;
}

int AgentBinding::cohesion(lua_State* L) {
    lua::Stack::push(L, check(L).cohesion(lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 2)));
    return 1;
}

// Steers around circles with `avoid(circles, lookAhead)`, where each one is `{center, radius}`.
int AgentBinding::avoid(lua_State* L) {
    lua::Stack::push(L, check(L).avoid(lua::Stack::read<std::vector<haylen::math::Circle2D>>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

int AgentBinding::wander(lua_State* L) {
    ScriptedAgent2D& self = lua::Userdata::check<ScriptedAgent2D>(L, 1);
    lua::Stack::push(L, self.wanderer.steer(self.agent, lua::Stack::read<float>(L, 2)));
    return 1;
}

int AgentBinding::apply(lua_State* L) {
    check(L).apply(lua::Stack::read<haylen::math::Vec2>(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

template <float haylen::navigation2d::Wanderer2D::Settings::* Field> int AgentBinding::getWander(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedAgent2D>(L, 1).wanderer.getSettings().*Field);
    return 1;
}

template <float haylen::navigation2d::Wanderer2D::Settings::* Field> int AgentBinding::setWander(lua_State* L) {
    haylen::navigation2d::Wanderer2D& wanderer = lua::Userdata::check<ScriptedAgent2D>(L, 1).wanderer;
    haylen::navigation2d::Wanderer2D::Settings settings = wanderer.getSettings();
    settings.*Field = lua::Stack::read<float>(L, 3);
    wanderer.setSettings(settings);
    return 0;
}

void AgentBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedAgent2D>(L).nestedField<&ScriptedAgent2D::agent, &haylen::navigation2d::SteeringAgent2D::position>("position").nestedField<&ScriptedAgent2D::agent, &haylen::navigation2d::SteeringAgent2D::velocity>("velocity").nestedField<&ScriptedAgent2D::agent, &haylen::navigation2d::SteeringAgent2D::maxSpeed>("maxSpeed").nestedField<&ScriptedAgent2D::agent, &haylen::navigation2d::SteeringAgent2D::maxForce>("maxForce").property("wanderDistance", &lua::Binding::native<&getWander<&haylen::navigation2d::Wanderer2D::Settings::distance>>, &lua::Binding::native<&setWander<&haylen::navigation2d::Wanderer2D::Settings::distance>>).property("wanderRadius", &lua::Binding::native<&getWander<&haylen::navigation2d::Wanderer2D::Settings::radius>>, &lua::Binding::native<&setWander<&haylen::navigation2d::Wanderer2D::Settings::radius>>).property("wanderJitter", &lua::Binding::native<&getWander<&haylen::navigation2d::Wanderer2D::Settings::jitter>>, &lua::Binding::native<&setWander<&haylen::navigation2d::Wanderer2D::Settings::jitter>>).function("seek", &lua::Binding::native<&seek>).function("flee", &lua::Binding::native<&flee>).function("arrive", &lua::Binding::native<&arrive>).function("separation", &lua::Binding::native<&separation>).function("alignment", &lua::Binding::native<&alignment>).function("cohesion", &lua::Binding::native<&cohesion>).function("avoid", &lua::Binding::native<&avoid>).function("wander", &lua::Binding::native<&wander>).function("apply", &lua::Binding::native<&apply>).install();
}

} // namespace haylen::lua::navigation2d
