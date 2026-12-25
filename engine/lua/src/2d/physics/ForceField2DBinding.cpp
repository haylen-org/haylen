#include "2d/physics/ForceField2DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Owner2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::ForceField2D>> {
    static constexpr const char* kName = "haylen.ForceField2D";
    using Storage = lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::ForceField2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

haylen::physics2d::ForceField2D& ForceField2DBinding::check(lua_State* L) {
    return Owner2DBinding<haylen::physics2d::ForceField2D>::check(L, "force field");
}

// Creates a field with `world:addForceField({kind, position, radius, size, points, strength, direction, falloff, minDistance, acceleration, density, linearDrag, angularDrag, airDrag, lift, flow, exclusions, category, mask, group, enabled})`. Its user value is the world object.
int ForceField2DBinding::addForceField(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFieldFields});
    haylen::physics2d::ForceField2D::Options options;
    fields.read("kind", options.kind);
    fields.read("position", options.position);
    fields.read("radius", options.radius);
    fields.read("size", options.size);
    fields.read("points", options.points);
    fields.read("strength", options.strength);
    fields.read("direction", options.direction);
    fields.read("falloff", options.falloff);
    fields.read("minDistance", options.minDistance);
    fields.read("acceleration", options.acceleration);
    fields.read("density", options.density);
    fields.read("linearDrag", options.linearDrag);
    fields.read("angularDrag", options.angularDrag);
    fields.read("airDrag", options.airDrag);
    fields.read("lift", options.lift);
    fields.read("flow", options.flow);
    fields.read("enabled", options.enabled);
    if (lua_getfield(L, 2, "exclusions") != LUA_TNIL) {
        options.exclusions = readExclusions(L, lua_gettop(L));
    }

    lua_pop(L, 1);
    options.filter = CollisionShape2DBinding::readFilter(L, 2, fields, {});
    lua::Userdata::emplace<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::ForceField2D>>(L, world, std::make_shared<haylen::physics2d::ForceField2D>(*world, options));
    Owner2DBinding<haylen::physics2d::ForceField2D>::keep(L);
    return 1;
}

int ForceField2DBinding::getKind(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().kind);
    return 1;
}

int ForceField2DBinding::isEnabled(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().enabled);
    return 1;
}

int ForceField2DBinding::setEnabled(lua_State* L) {
    check(L).setEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

int ForceField2DBinding::getStrength(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().strength);
    return 1;
}

int ForceField2DBinding::setStrength(lua_State* L) {
    check(L).setStrength(lua::Stack::read<float>(L, 3));
    return 0;
}

int ForceField2DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().position);
    return 1;
}

int ForceField2DBinding::setPosition(lua_State* L) {
    check(L).setPosition(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int ForceField2DBinding::getDirection(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().direction);
    return 1;
}

int ForceField2DBinding::setDirection(lua_State* L) {
    check(L).setDirection(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int ForceField2DBinding::getFlow(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().flow);
    return 1;
}

int ForceField2DBinding::setFlow(lua_State* L) {
    check(L).setFlow(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int ForceField2DBinding::getDensity(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().density);
    return 1;
}

int ForceField2DBinding::setDensity(lua_State* L) {
    check(L).setDensity(lua::Stack::read<float>(L, 3));
    return 0;
}

int ForceField2DBinding::getLinearDrag(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().linearDrag);
    return 1;
}

int ForceField2DBinding::setLinearDrag(lua_State* L) {
    check(L).setLinearDrag(lua::Stack::read<float>(L, 3));
    return 0;
}

int ForceField2DBinding::getAngularDrag(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().angularDrag);
    return 1;
}

int ForceField2DBinding::setAngularDrag(lua_State* L) {
    check(L).setAngularDrag(lua::Stack::read<float>(L, 3));
    return 0;
}

int ForceField2DBinding::getAirDrag(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().airDrag);
    return 1;
}

int ForceField2DBinding::setAirDrag(lua_State* L) {
    check(L).setAirDrag(lua::Stack::read<float>(L, 3));
    return 0;
}

int ForceField2DBinding::getLift(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().lift);
    return 1;
}

int ForceField2DBinding::setLift(lua_State* L) {
    check(L).setLift(lua::Stack::read<float>(L, 3));
    return 0;
}

std::vector<haylen::physics2d::ForceField2D::Exclusion> ForceField2DBinding::readExclusions(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    std::vector<haylen::physics2d::ForceField2D::Exclusion> exclusions;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, index));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, item);
        lua::Table::requireItemType(L, "exclusions", item, LUA_TTABLE);
        const int entry = lua_gettop(L);
        const lua::Options fields(L, entry, {kExclusionFields});
        haylen::physics2d::ForceField2D::Exclusion exclusion;
        if (lua_getfield(L, entry, "body") != LUA_TNIL) {
            exclusion.body = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, -1).handle;
        }

        lua_pop(L, 1);
        fields.read("position", exclusion.position);
        fields.read("rotation", exclusion.rotation);
        fields.read("size", exclusion.size);
        exclusions.push_back(exclusion);
        lua_pop(L, 1);
    }

    return exclusions;
}

// Returns the exclusions as a list of `{body, position, rotation, size}`, without those whose body was destroyed.
int ForceField2DBinding::getExclusions(lua_State* L) {
    const std::vector<haylen::physics2d::ForceField2D::Exclusion>& exclusions = check(L).getOptions().exclusions;
    lua_getiuservalue(L, 1, 1);
    const int world = lua_gettop(L);
    lua_createtable(L, static_cast<int>(exclusions.size()), 0);
    lua_Integer item = 0;
    for (const haylen::physics2d::ForceField2D::Exclusion& exclusion : exclusions) {
        if (exclusion.body && !exclusion.body->isValid()) {
            continue;
        }

        lua_createtable(L, 0, 4);
        if (exclusion.body) {
            Physics2DBinding::push(L, world, *exclusion.body);
            lua_setfield(L, -2, "body");
        }

        lua::Stack::push(L, exclusion.position);
        lua_setfield(L, -2, "position");
        lua::Stack::push(L, exclusion.rotation);
        lua_setfield(L, -2, "rotation");
        lua::Stack::push(L, exclusion.size);
        lua_setfield(L, -2, "size");
        lua_rawseti(L, -2, ++item);
    }

    return 1;
}

int ForceField2DBinding::setExclusions(lua_State* L) {
    check(L).setExclusions(readExclusions(L, 3));
    return 0;
}

int ForceField2DBinding::getBounds(lua_State* L) {
    lua::Stack::push(L, check(L).getBounds());
    return 1;
}

int ForceField2DBinding::getBodyCount(lua_State* L) {
    lua::Stack::push(L, check(L).getBodyCount());
    return 1;
}

void ForceField2DBinding::install(lua_State* L) {
    lua::ClassBuilder<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::ForceField2D>>(L).function("destroy", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::ForceField2D>::destroy>).property("valid", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::ForceField2D>::isValid>).property("kind", &lua::Binding::native<&getKind>).property("enabled", &lua::Binding::native<&isEnabled>, &lua::Binding::native<&setEnabled>).property("strength", &lua::Binding::native<&getStrength>, &lua::Binding::native<&setStrength>).property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>).property("direction", &lua::Binding::native<&getDirection>, &lua::Binding::native<&setDirection>).property("flow", &lua::Binding::native<&getFlow>, &lua::Binding::native<&setFlow>).property("density", &lua::Binding::native<&getDensity>, &lua::Binding::native<&setDensity>).property("linearDrag", &lua::Binding::native<&getLinearDrag>, &lua::Binding::native<&setLinearDrag>).property("angularDrag", &lua::Binding::native<&getAngularDrag>, &lua::Binding::native<&setAngularDrag>).property("airDrag", &lua::Binding::native<&getAirDrag>, &lua::Binding::native<&setAirDrag>).property("lift", &lua::Binding::native<&getLift>, &lua::Binding::native<&setLift>).property("exclusions", &lua::Binding::native<&getExclusions>, &lua::Binding::native<&setExclusions>).property("bounds", &lua::Binding::native<&getBounds>).property("bodyCount", &lua::Binding::native<&getBodyCount>).install();
}

} // namespace haylen::lua::physics2d
