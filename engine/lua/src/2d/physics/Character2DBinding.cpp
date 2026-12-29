#include "2d/physics/Character2DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <stdexcept>

#include "2d/physics/Body2DBinding.hpp"
#include "2d/physics/BodyComponent2DBinding.hpp"
#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Owner2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "physics/HelperObjects.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Character2D>> {
    static constexpr const char* kName = "haylen.Character2D";
    using Storage = lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Character2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

haylen::physics2d::Character2D& Character2DBinding::check(lua_State* L) {
    return Owner2DBinding<haylen::physics2d::Character2D>::check(L, "character");
}

// Creates a character with `world:addCharacter({shape, position, maxSlopeAngle, stepHeight, floorDistance, strength, category, mask, group})`. Its user value is the world object.
int Character2DBinding::addCharacter(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields});
    if (lua_getfield(L, 2, "shape") == LUA_TNIL) {
        throw std::runtime_error("A 2D character needs the option \"shape\", such as \"physics2d.newCapsule({0, -12}, {0, 12}, 12)\".");
    }

    haylen::physics2d::Character2D::Options options;
    options.shape = CollisionShape2DBinding::check(L, -1);
    lua_pop(L, 1);
    fields.read("position", options.position);
    fields.read("maxSlopeAngle", options.maxSlopeAngle);
    fields.read("stepHeight", options.stepHeight);
    fields.read("floorDistance", options.floorDistance);
    fields.read("strength", options.strength);
    options.filter = CollisionShape2DBinding::readFilter(L, 2, fields, {});

    const auto character = std::make_shared<haylen::physics2d::Character2D>(*world, options);
    lua::Userdata::emplace<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Character2D>>(L, world, character);
    Owner2DBinding<haylen::physics2d::Character2D>::keep(L, character->getBody().getId());
    return 1;
}

int Character2DBinding::move(lua_State* L) {
    lua::Stack::push(L, check(L).move(lua::Stack::read<haylen::math::Vec2>(L, 2)));
    return 1;
}

int Character2DBinding::clip(lua_State* L) {
    lua::Stack::push(L, check(L).clip(lua::Stack::read<haylen::math::Vec2>(L, 2)));
    return 1;
}

// Lets the character pass one-way platforms with `dropThrough([seconds])`, for 0.2 seconds by default.
int Character2DBinding::dropThrough(lua_State* L) {
    check(L).dropThrough(lua::Converter<float>::readOr(L, 2, Body2DBinding::kDropSeconds));
    return 0;
}

int Character2DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition());
    return 1;
}

int Character2DBinding::setPosition(lua_State* L) {
    check(L).setPosition(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Character2DBinding::getX(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition().x);
    return 1;
}

int Character2DBinding::getY(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition().y);
    return 1;
}

int Character2DBinding::isOnGround(lua_State* L) {
    lua::Stack::push(L, check(L).isOnGround());
    return 1;
}

int Character2DBinding::ground(lua_State* L) {
    const haylen::physics2d::CharacterGround2D standing = check(L).getGround();
    lua_getiuservalue(L, 1, 1);
    pushGround(L, -1, standing);
    return 1;
}

void Character2DBinding::pushGround(lua_State* L, int worldIndex, const haylen::physics2d::CharacterGround2D& standing) {
    const int world = lua_absindex(L, worldIndex);
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, standing.state);
    lua_setfield(L, -2, "state");
    lua::Stack::push(L, standing.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, standing.normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, standing.velocity);
    lua_setfield(L, -2, "velocity");
    if (standing.body) {
        Physics2DBinding::push(L, world, *standing.body);
        lua_setfield(L, -2, "body");
    }
}

int Character2DBinding::isOnWall(lua_State* L) {
    lua::Stack::push(L, check(L).isOnWall());
    return 1;
}

int Character2DBinding::isOnCeiling(lua_State* L) {
    lua::Stack::push(L, check(L).isOnCeiling());
    return 1;
}

int Character2DBinding::getBody(lua_State* L) {
    const haylen::physics2d::Body2D body = check(L).getBody();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

// Switches to another shape with `switchShape(shape)` and returns whether it fit where the character stands.
int Character2DBinding::switchShape(lua_State* L) {
    lua::Stack::push(L, check(L).switchShape(CollisionShape2DBinding::check(L, 2)));
    return 1;
}

int Character2DBinding::getShape(lua_State* L) {
    CollisionShape2DBinding::push(L, check(L).getShape());
    return 1;
}

int Character2DBinding::getMaxSlopeAngle(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().maxSlopeAngle);
    return 1;
}

int Character2DBinding::setMaxSlopeAngle(lua_State* L) {
    check(L).setMaxSlopeAngle(lua::Stack::read<float>(L, 3));
    return 0;
}

int Character2DBinding::getStepHeight(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().stepHeight);
    return 1;
}

int Character2DBinding::getFloorDistance(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().floorDistance);
    return 1;
}

int Character2DBinding::setFloorDistance(lua_State* L) {
    check(L).setFloorDistance(lua::Stack::read<float>(L, 3));
    return 0;
}

int Character2DBinding::getStrength(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().strength);
    return 1;
}

void Character2DBinding::install(lua_State* L) {
    lua::ClassBuilder<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Character2D>>(L).function("move", &lua::Binding::native<&move>).function("clip", &lua::Binding::native<&clip>).function("switchShape", &lua::Binding::native<&switchShape>).function("dropThrough", &lua::Binding::native<&dropThrough>).function("ground", &lua::Binding::native<&ground>).function("destroy", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::Character2D>::destroy>).property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>).property("x", &lua::Binding::native<&getX>).property("y", &lua::Binding::native<&getY>).property("onGround", &lua::Binding::native<&isOnGround>).property("onWall", &lua::Binding::native<&isOnWall>).property("onCeiling", &lua::Binding::native<&isOnCeiling>).property("body", &lua::Binding::native<&getBody>).property("shape", &lua::Binding::native<&getShape>).property("maxSlopeAngle", &lua::Binding::native<&getMaxSlopeAngle>, &lua::Binding::native<&setMaxSlopeAngle>).property("stepHeight", &lua::Binding::native<&getStepHeight>).property("floorDistance", &lua::Binding::native<&getFloorDistance>, &lua::Binding::native<&setFloorDistance>).property("strength", &lua::Binding::native<&getStrength>).property("valid", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::Character2D>::isValid>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Character2D>>>).install();
    lua::physics::HelperObjects<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Character2D, BodyComponent2DBinding>::add(L);
}

} // namespace haylen::lua::physics2d
