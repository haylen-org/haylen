#include "3d/physics/RigidCharacter3DBinding.hpp"

#include <memory>
#include <stdexcept>

#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/CharacterGround3DBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/Vehicle3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "physics/HelperObjects.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::RigidCharacter3D;

RigidCharacter3D& RigidCharacter3DBinding::check(lua_State* L) {
    ScriptedCharacter& scripted = lua::Userdata::check<ScriptedCharacter>(L, 1);
    if (scripted.world->isDestroyed()) {
        throw std::runtime_error("The 3D physics world of the rigid character was destroyed.");
    }

    if (!scripted.helper->isValid()) {
        throw std::runtime_error("The 3D rigid character was destroyed.");
    }

    return *scripted.helper;
}

// Makes a rigid character with `world:addRigidCharacter({shape, position, rotation, up, maxSlopeAngle, mass, friction, gravityScale, category, mask})`. Its user value is the world object.
int RigidCharacter3DBinding::addRigidCharacter(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kCharacterFields});
    Options options;
    if (lua_getfield(L, 2, "shape") == LUA_TNIL) {
        throw std::runtime_error("A 3D rigid character needs the option \"shape\", such as \"physics3d.newCapsule(1.8, 0.3)\".");
    }

    options.shape = CollisionShape3DBinding::check(L, -1);
    lua_pop(L, 1);
    fields.read("position", options.position);
    fields.read("rotation", options.rotation);
    fields.read("up", options.up);
    fields.read("maxSlopeAngle", options.maxSlopeAngle);
    fields.read("mass", options.mass);
    fields.read("friction", options.friction);
    fields.read("gravityScale", options.gravityScale);
    if (lua_getfield(L, 2, "category") != LUA_TNIL) {
        options.category = Body3DBinding::readCategories(L, -1, "a 3D rigid character", "category");
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
        options.mask = Body3DBinding::readCategories(L, -1, "a 3D rigid character", "mask");
    }

    lua_pop(L, 1);
    lua::Userdata::emplace<ScriptedCharacter>(L, world, std::make_shared<haylen::physics3d::RigidCharacter3D>(*world, std::move(options)));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1);
    return 1;
}

// Switches to another shape with `switchShape(shape)` and returns whether it fit where the character stands.
int RigidCharacter3DBinding::switchShape(lua_State* L) {
    lua::Stack::push(L, check(L).switchShape(CollisionShape3DBinding::check(L, 2)));
    return 1;
}

int RigidCharacter3DBinding::ground(lua_State* L) {
    const haylen::physics3d::CharacterGround3D standing = check(L).getGround();
    lua_getiuservalue(L, 1, 1);
    CharacterGround3DBinding::push(L, -1, standing);
    lua_remove(L, -2);
    return 1;
}

int RigidCharacter3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedCharacter>(L, 1).helper->destroy();
    lua_getiuservalue(L, 1, 1);
    lua::KeptObjects::release(L, -1, 1);
    return 0;
}

int RigidCharacter3DBinding::isValid(lua_State* L) {
    const ScriptedCharacter& scripted = lua::Userdata::check<ScriptedCharacter>(L, 1);
    lua::Stack::push(L, scripted.isValid());
    return 1;
}

int RigidCharacter3DBinding::getVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getVelocity());
    return 1;
}

int RigidCharacter3DBinding::setVelocity(lua_State* L) {
    check(L).setVelocity(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int RigidCharacter3DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getTransform().position);
    return 1;
}

int RigidCharacter3DBinding::setPosition(lua_State* L) {
    RigidCharacter3D& character = check(L);
    character.setTransform({.position = lua::Stack::read<haylen::math::Vec3>(L, 3), .rotation = character.getTransform().rotation});
    return 0;
}

int RigidCharacter3DBinding::getRotation(lua_State* L) {
    lua::Stack::push(L, check(L).getTransform().rotation);
    return 1;
}

int RigidCharacter3DBinding::setRotation(lua_State* L) {
    RigidCharacter3D& character = check(L);
    character.setTransform({.position = character.getTransform().position, .rotation = lua::Stack::read<haylen::math::Quat>(L, 3)});
    return 0;
}

int RigidCharacter3DBinding::isOnGround(lua_State* L) {
    lua::Stack::push(L, check(L).isOnGround());
    return 1;
}

int RigidCharacter3DBinding::getShape(lua_State* L) {
    CollisionShape3DBinding::push(L, check(L).getOptions().shape);
    return 1;
}

int RigidCharacter3DBinding::getBody(lua_State* L) {
    const haylen::physics3d::Body3D body = check(L).getBody();
    lua_getiuservalue(L, 1, 1);
    Physics3DBinding::pushBody(L, -1, body);
    lua_remove(L, -2);
    return 1;
}

template <auto Field> int RigidCharacter3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().*Field);
    return 1;
}

template <auto Field, typename Value> int RigidCharacter3DBinding::setOption(lua_State* L) {
    RigidCharacter3D& character = check(L);
    Options options = character.getOptions();
    options.*Field = lua::Stack::read<Value>(L, 3);
    character.setOptions(options);
    return 0;
}

void RigidCharacter3DBinding::install(lua_State* L) {
    using haylen::math::Vec3;
    lua::ClassBuilder<ScriptedCharacter>(L).function("switchShape", &lua::Binding::native<&switchShape>).function("ground", &lua::Binding::native<&ground>).function("destroy", &lua::Binding::native<&destroy>).property("valid", &lua::Binding::native<&isValid>).property("velocity", &lua::Binding::native<&getVelocity>, &lua::Binding::native<&setVelocity>).property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>).property("rotation", &lua::Binding::native<&getRotation>, &lua::Binding::native<&setRotation>).property("onGround", &lua::Binding::native<&isOnGround>).property("shape", &lua::Binding::native<&getShape>).property("body", &lua::Binding::native<&getBody>).property("up", &lua::Binding::native<&getOption<&Options::up>>, &lua::Binding::native<&setOption<&Options::up, Vec3>>).property("maxSlopeAngle", &lua::Binding::native<&getOption<&Options::maxSlopeAngle>>, &lua::Binding::native<&setOption<&Options::maxSlopeAngle, float>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<ScriptedCharacter>>).install();
    lua::physics::HelperObjects<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::RigidCharacter3D, Vehicle3DBinding>::add(L);
}

} // namespace haylen::lua::physics3d
