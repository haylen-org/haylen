#include "3d/navigation/SteeringAgent3DBinding.hpp"

#include <cstdint>
#include <vector>

#include "3d/navigation/ScriptedSteeringAgent3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::lua {

template <> struct Type<lua::navigation3d::ScriptedSteeringAgent3D> {
    static constexpr const char* kName = "haylen.SteeringAgent3D";
    using Storage = lua::navigation3d::ScriptedSteeringAgent3D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation3d {

haylen::navigation3d::SteeringAgent3D& SteeringAgent3DBinding::check(lua_State* L) {
    return lua::Userdata::check<ScriptedSteeringAgent3D>(L, 1).agent;
}

int SteeringAgent3DBinding::create(lua_State* L) {
    haylen::navigation3d::SteeringAgent3D agent;
    haylen::navigation3d::Wanderer3D::Settings wander;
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

    lua::Userdata::emplace<ScriptedSteeringAgent3D>(L, ScriptedSteeringAgent3D{.agent = agent, .wanderer = haylen::navigation3d::Wanderer3D(static_cast<std::uint64_t>(seed), wander)});
    return 1;
}

int SteeringAgent3DBinding::seek(lua_State* L) {
    lua::Stack::push(L, check(L).seek(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int SteeringAgent3DBinding::flee(lua_State* L) {
    lua::Stack::push(L, check(L).flee(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int SteeringAgent3DBinding::arrive(lua_State* L) {
    lua::Stack::push(L, check(L).arrive(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

int SteeringAgent3DBinding::separation(lua_State* L) {
    lua::Stack::push(L, check(L).separation(lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

int SteeringAgent3DBinding::alignment(lua_State* L) {
    lua::Stack::push(L, check(L).alignment(lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 2)));
    return 1;
}

int SteeringAgent3DBinding::cohesion(lua_State* L) {
    lua::Stack::push(L, check(L).cohesion(lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 2)));
    return 1;
}

// Steers around spheres with `avoid(spheres, lookAhead)`, where each one is a `Sphere3D`.
int SteeringAgent3DBinding::avoid(lua_State* L) {
    lua::Stack::push(L, check(L).avoid(lua::Stack::read<std::vector<haylen::math::Sphere3D>>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

int SteeringAgent3DBinding::wander(lua_State* L) {
    ScriptedSteeringAgent3D& self = lua::Userdata::check<ScriptedSteeringAgent3D>(L, 1);
    lua::Stack::push(L, self.wanderer.steer(self.agent, lua::Stack::read<float>(L, 2)));
    return 1;
}

int SteeringAgent3DBinding::apply(lua_State* L) {
    check(L).apply(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

template <float haylen::navigation3d::Wanderer3D::Settings::* Field> int SteeringAgent3DBinding::getWander(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedSteeringAgent3D>(L, 1).wanderer.getSettings().*Field);
    return 1;
}

template <float haylen::navigation3d::Wanderer3D::Settings::* Field> int SteeringAgent3DBinding::setWander(lua_State* L) {
    haylen::navigation3d::Wanderer3D& wanderer = lua::Userdata::check<ScriptedSteeringAgent3D>(L, 1).wanderer;
    haylen::navigation3d::Wanderer3D::Settings settings = wanderer.getSettings();
    settings.*Field = lua::Stack::read<float>(L, 3);
    wanderer.setSettings(settings);
    return 0;
}

void SteeringAgent3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedSteeringAgent3D>(L).nestedField<&ScriptedSteeringAgent3D::agent, &haylen::navigation3d::SteeringAgent3D::position>("position").nestedField<&ScriptedSteeringAgent3D::agent, &haylen::navigation3d::SteeringAgent3D::velocity>("velocity").nestedField<&ScriptedSteeringAgent3D::agent, &haylen::navigation3d::SteeringAgent3D::maxSpeed>("maxSpeed").nestedField<&ScriptedSteeringAgent3D::agent, &haylen::navigation3d::SteeringAgent3D::maxForce>("maxForce").property("wanderDistance", &lua::Binding::native<&getWander<&haylen::navigation3d::Wanderer3D::Settings::distance>>, &lua::Binding::native<&setWander<&haylen::navigation3d::Wanderer3D::Settings::distance>>).property("wanderRadius", &lua::Binding::native<&getWander<&haylen::navigation3d::Wanderer3D::Settings::radius>>, &lua::Binding::native<&setWander<&haylen::navigation3d::Wanderer3D::Settings::radius>>).property("wanderJitter", &lua::Binding::native<&getWander<&haylen::navigation3d::Wanderer3D::Settings::jitter>>, &lua::Binding::native<&setWander<&haylen::navigation3d::Wanderer3D::Settings::jitter>>).function("seek", &lua::Binding::native<&seek>).function("flee", &lua::Binding::native<&flee>).function("arrive", &lua::Binding::native<&arrive>).function("separation", &lua::Binding::native<&separation>).function("alignment", &lua::Binding::native<&alignment>).function("cohesion", &lua::Binding::native<&cohesion>).function("avoid", &lua::Binding::native<&avoid>).function("wander", &lua::Binding::native<&wander>).function("apply", &lua::Binding::native<&apply>).install();
}

} // namespace haylen::lua::navigation3d
