#include "2d/physics/RigidCharacter2DBinding.hpp"

#include <lua.hpp>
#include <memory>
#include <stdexcept>

#include "2d/physics/Character2DBinding.hpp"
#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Owner2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/physics/RigidCharacter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::RigidCharacter2D>> {
    static constexpr const char* kName = "haylen.RigidCharacter2D";
    using Storage = lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::RigidCharacter2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

haylen::physics2d::RigidCharacter2D& RigidCharacter2DBinding::check(lua_State* L) {
    return Owner2DBinding<haylen::physics2d::RigidCharacter2D>::check(L, "2D rigid character");
}

// Makes a rigid character with `world:addRigidCharacter({shape, position, maxSlopeAngle, mass, friction, gravityScale, category, mask, group})`. Its user value is the world object.
int RigidCharacter2DBinding::addRigidCharacter(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields});
    haylen::physics2d::RigidCharacter2D::Options options;
    if (lua_getfield(L, 2, "shape") == LUA_TNIL) {
        throw std::runtime_error("A 2D rigid character needs the option \"shape\", such as \"physics2d.newCapsule({0, -12}, {0, 12}, 12)\".");
    }

    options.shape = CollisionShape2DBinding::check(L, -1);
    lua_pop(L, 1);
    fields.read("position", options.position);
    fields.read("maxSlopeAngle", options.maxSlopeAngle);
    fields.read("mass", options.mass);
    fields.read("friction", options.friction);
    fields.read("gravityScale", options.gravityScale);
    options.filter = CollisionShape2DBinding::readFilter(L, 2, fields, {});

    const auto character = std::make_shared<haylen::physics2d::RigidCharacter2D>(*world, options);
    lua::Userdata::emplace<Owner2DBinding<haylen::physics2d::RigidCharacter2D>::Scripted>(L, world, character);
    Owner2DBinding<haylen::physics2d::RigidCharacter2D>::keep(L, character->getBody().getId());
    return 1;
}

// Switches to another shape with `switchShape(shape)` and returns whether it fit where the character stands.
int RigidCharacter2DBinding::switchShape(lua_State* L) {
    lua::Stack::push(L, check(L).switchShape(CollisionShape2DBinding::check(L, 2)));
    return 1;
}

int RigidCharacter2DBinding::ground(lua_State* L) {
    const haylen::physics2d::CharacterGround2D standing = check(L).getGround();
    lua_getiuservalue(L, 1, 1);
    Character2DBinding::pushGround(L, -1, standing);
    return 1;
}

int RigidCharacter2DBinding::getVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getVelocity());
    return 1;
}

int RigidCharacter2DBinding::setVelocity(lua_State* L) {
    check(L).setVelocity(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int RigidCharacter2DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition());
    return 1;
}

int RigidCharacter2DBinding::setPosition(lua_State* L) {
    check(L).setPosition(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int RigidCharacter2DBinding::getX(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition().x);
    return 1;
}

int RigidCharacter2DBinding::getY(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition().y);
    return 1;
}

int RigidCharacter2DBinding::isOnGround(lua_State* L) {
    lua::Stack::push(L, check(L).isOnGround());
    return 1;
}

int RigidCharacter2DBinding::getShape(lua_State* L) {
    CollisionShape2DBinding::push(L, check(L).getShape());
    return 1;
}

int RigidCharacter2DBinding::getBody(lua_State* L) {
    const haylen::physics2d::Body2D body = check(L).getBody();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

int RigidCharacter2DBinding::getMaxSlopeAngle(lua_State* L) {
    lua::Stack::push(L, check(L).getMaxSlopeAngle());
    return 1;
}

int RigidCharacter2DBinding::setMaxSlopeAngle(lua_State* L) {
    check(L).setMaxSlopeAngle(lua::Stack::read<float>(L, 3));
    return 0;
}

void RigidCharacter2DBinding::install(lua_State* L) {
    using Owned = Owner2DBinding<haylen::physics2d::RigidCharacter2D>;
    lua::ClassBuilder<Owned::Scripted>(L).function("switchShape", &lua::Binding::native<&switchShape>).function("ground", &lua::Binding::native<&ground>).function("destroy", &lua::Binding::native<&Owned::destroy>).property("valid", &lua::Binding::native<&Owned::isValid>).property("velocity", &lua::Binding::native<&getVelocity>, &lua::Binding::native<&setVelocity>).property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>).property("x", &lua::Binding::native<&getX>).property("y", &lua::Binding::native<&getY>).property("onGround", &lua::Binding::native<&isOnGround>).property("shape", &lua::Binding::native<&getShape>).property("body", &lua::Binding::native<&getBody>).property("maxSlopeAngle", &lua::Binding::native<&getMaxSlopeAngle>, &lua::Binding::native<&setMaxSlopeAngle>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Owned::Scripted>>).install();
}

} // namespace haylen::lua::physics2d
