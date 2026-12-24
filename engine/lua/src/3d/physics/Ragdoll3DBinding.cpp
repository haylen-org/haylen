#include "3d/physics/Ragdoll3DBinding.hpp"

#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/animation/Skeleton3DBinding.hpp"
#include "3d/animation/SkeletonModifier3DBinding.hpp"
#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Joint3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/Vehicle3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "physics/HelperObjects.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics3d {

Ragdoll3DBinding::Ragdoll& Ragdoll3DBinding::check(lua_State* L) {
    ScriptedRagdoll& scripted = lua::Userdata::check<ScriptedRagdoll>(L, 1);
    if (scripted.world->isDestroyed()) {
        throw std::runtime_error("The 3D physics world of the ragdoll was destroyed.");
    }

    if (!scripted.helper->isValid()) {
        throw std::runtime_error("The 3D ragdoll was destroyed.");
    }

    return *scripted.helper;
}

Ragdoll3DBinding::Ragdoll::Part Ragdoll3DBinding::readPart(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    const lua::Options fields(L, table, {kPartFields});
    Ragdoll::Part part;
    fields.read("bone", part.bone);
    if (lua_getfield(L, table, "shape") != LUA_TNIL) {
        part.shape = CollisionShape3DBinding::check(L, -1);
    }

    lua_pop(L, 1);
    fields.read("position", part.position);
    fields.read("rotation", part.rotation);
    fields.read("mass", part.mass);
    fields.read("axis", part.axis);
    fields.read("swingLimit", part.swingLimit);
    fields.read("twistLower", part.twistLower);
    fields.read("twistUpper", part.twistUpper);
    return part;
}

haylen::physics3d::Body3D::Transform Ragdoll3DBinding::readPlacement(lua_State* L, int index) {
    haylen::physics3d::Body3D::Transform placement;
    if (lua_isnoneornil(L, index)) {
        return placement;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kPlacementFields});
    fields.read("position", placement.position);
    fields.read("rotation", placement.rotation);
    return placement;
}

std::size_t Ragdoll3DBinding::readPartIndex(lua_State* L, int index, const Ragdoll& ragdoll) {
    const auto part = lua::Stack::read<lua_Integer>(L, index);
    luaL_argcheck(L, part >= 1 && static_cast<std::size_t>(part) <= ragdoll.getPartCount(), index, "the part is outside the ragdoll");
    return static_cast<std::size_t>(part - 1);
}

// Makes a ragdoll with `world:addRagdoll(options)`, whose parts are a list of tables, and which keeps its world alive.
int Ragdoll3DBinding::addRagdoll(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kOptionFields});
    Ragdoll::Options options;
    if (lua_getfield(L, 2, "skeleton") != LUA_TNIL) {
        options.skeleton = lua::animation3d::Skeleton3DBinding::checkSkeleton(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 2, "parts") != LUA_TNIL) {
        const int parts = lua_gettop(L);
        luaL_checktype(L, parts, LUA_TTABLE);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, parts));
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, parts, item);
            lua::Table::requireItemType(L, "parts", item, LUA_TTABLE);
            options.parts.push_back(readPart(L, -1));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
    fields.read("position", options.placement.position);
    fields.read("rotation", options.placement.rotation);
    fields.read("motorFrequency", options.motorFrequency);
    fields.read("motorDamping", options.motorDamping);
    fields.read("maxMotorTorque", options.maxMotorTorque);
    fields.read("linearDamping", options.linearDamping);
    fields.read("angularDamping", options.angularDamping);
    if (lua_getfield(L, 2, "category") != LUA_TNIL) {
        options.filter.category = Body3DBinding::readCategories(L, -1, "a 3D ragdoll", "category");
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
        options.filter.mask = Body3DBinding::readCategories(L, -1, "a 3D ragdoll", "mask");
    }

    lua_pop(L, 1);
    fields.read("group", options.filter.group);
    auto made = std::make_shared<Ragdoll>(*world, std::move(options));
    const ScriptedRagdoll& scripted = lua::Userdata::emplace<ScriptedRagdoll>(L, world, std::move(made));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1, scripted.helper->getBody(0).getId());
    return 1;
}

// Returns the body of a part with `ragdoll:body(part)`.
int Ragdoll3DBinding::getBody(lua_State* L) {
    const Ragdoll& ragdoll = check(L);
    const haylen::physics3d::Body3D body = ragdoll.getBody(readPartIndex(L, 2, ragdoll));
    lua_getiuservalue(L, 1, 1);
    Physics3DBinding::pushBody(L, -1, body);
    return 1;
}

// Returns the joint of a part to its parent part with `ragdoll:joint(part)`, or `nil` for the root part.
int Ragdoll3DBinding::getJoint(lua_State* L) {
    const Ragdoll& ragdoll = check(L);
    const std::optional<haylen::physics3d::Joint3D> joint = ragdoll.getJoint(readPartIndex(L, 2, ragdoll));
    if (!joint) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    Joint3DBinding::push(L, -1, *joint);
    return 1;
}

// Returns the part of a bone, counted from one, with `ragdoll:findPart(bone)`, or `nil` for a bone without a part.
int Ragdoll3DBinding::findPart(lua_State* L) {
    const std::optional<std::size_t> part = check(L).findPart(lua::Stack::read<std::string_view>(L, 2));
    if (!part) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushinteger(L, static_cast<lua_Integer>(*part) + 1);
    return 1;
}

// Places the parts at a pose with `ragdoll:setPose(pose[, {position, rotation}])`.
int Ragdoll3DBinding::setPose(lua_State* L) {
    Ragdoll& ragdoll = check(L);
    const haylen::physics3d::Body3D::Transform placement = readPlacement(L, 3);
    ragdoll.setPose(lua::animation3d::Skeleton3DBinding::checkPose(L, 2).pose, placement);
    return 0;
}

// Moves the kinematic parts along a pose with `ragdoll:moveToPose(pose, seconds[, {position, rotation}])`.
int Ragdoll3DBinding::moveToPose(lua_State* L) {
    Ragdoll& ragdoll = check(L);
    const auto seconds = lua::Stack::read<float>(L, 3);
    const haylen::physics3d::Body3D::Transform placement = readPlacement(L, 4);
    ragdoll.moveToPose(lua::animation3d::Skeleton3DBinding::checkPose(L, 2).pose, placement, seconds);
    return 0;
}

// Gives the motors the rotations of a pose with `ragdoll:driveToPose(pose)`.
int Ragdoll3DBinding::driveToPose(lua_State* L) {
    Ragdoll& ragdoll = check(L);
    ragdoll.driveToPose(lua::animation3d::Skeleton3DBinding::checkPose(L, 2).pose);
    return 0;
}

// Writes the pose of the bodies into a pose with `ragdoll:readPose(pose)`, and returns the position and the rotation of the placement.
int Ragdoll3DBinding::readPose(lua_State* L) {
    const Ragdoll& ragdoll = check(L);
    const haylen::physics3d::Body3D::Transform placement = ragdoll.readPose(lua::animation3d::Skeleton3DBinding::checkPose(L, 2).pose);
    lua::Stack::push(L, placement.position);
    lua::Stack::push(L, placement.rotation);
    return 2;
}

int Ragdoll3DBinding::getPartCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getPartCount()));
    return 1;
}

int Ragdoll3DBinding::isKinematic(lua_State* L) {
    lua::Stack::push(L, check(L).isKinematic());
    return 1;
}

int Ragdoll3DBinding::setKinematic(lua_State* L) {
    check(L).setKinematic(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Ragdoll3DBinding::getModifier(lua_State* L) {
    lua::Stack::push(L, check(L).getModifier());
    return 1;
}

int Ragdoll3DBinding::getMotorStrength(lua_State* L) {
    lua::Stack::push(L, check(L).getMotorStrength());
    return 1;
}

int Ragdoll3DBinding::setMotorStrength(lua_State* L) {
    check(L).setMotorStrength(lua::Stack::read<float>(L, 3));
    return 0;
}

int Ragdoll3DBinding::isValid(lua_State* L) {
    const ScriptedRagdoll& scripted = lua::Userdata::check<ScriptedRagdoll>(L, 1);
    lua::Stack::push(L, scripted.isValid());
    return 1;
}

int Ragdoll3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedRagdoll>(L, 1).helper->destroy();
    lua_getiuservalue(L, 1, 1);
    lua::KeptObjects::release(L, -1, 1);
    return 0;
}

void Ragdoll3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedRagdoll>(L).function("body", &lua::Binding::native<&getBody>).function("joint", &lua::Binding::native<&getJoint>).function("findPart", &lua::Binding::native<&findPart>).function("setPose", &lua::Binding::native<&setPose>).function("moveToPose", &lua::Binding::native<&moveToPose>).function("driveToPose", &lua::Binding::native<&driveToPose>).function("readPose", &lua::Binding::native<&readPose>).function("destroy", &lua::Binding::native<&destroy>).property("partCount", &lua::Binding::native<&getPartCount>).property("kinematic", &lua::Binding::native<&isKinematic>, &lua::Binding::native<&setKinematic>).property("motorStrength", &lua::Binding::native<&getMotorStrength>, &lua::Binding::native<&setMotorStrength>).property("modifier", &lua::Binding::native<&getModifier>).property("valid", &lua::Binding::native<&isValid>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<ScriptedRagdoll>>).install();
    lua::physics::HelperObjects<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::Ragdoll3D, Vehicle3DBinding>::add(L);
}

} // namespace haylen::lua::physics3d
